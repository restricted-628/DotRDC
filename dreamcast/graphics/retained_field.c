#include "retained_field.h"
#include "effect_packet_move.h"

#include <errno.h>
#include <string.h>

int dotr_retained_field_bind(dotr_retained_field_mesh_t *out,
                             const pvr_chunk_cache_draw_t *draw, size_t projected_count) {
    if(!out || !draw || !projected_count)
        return -EINVAL;
    const pvr_chunk_model_cache_t *cache = &draw->cache;
    if(cache->version != PVR_CHUNK_CACHE_VERSION || !cache->vertex_count || !cache->source_indices)
        return -EINVAL;
    for(size_t i = 0; i < cache->vertex_count; ++i) {
        if(cache->source_indices[i] >= projected_count)
            return -ERANGE;
    }
    *out = (dotr_retained_field_mesh_t){cache, projected_count, NULL};
    return 0;
}

static pvr_vertex_t make_vertex(const dotr_retained_field_mesh_t *mesh, size_t index, uint32_t strip_color,
                                const dotr_model_vertex_t *projection,
                                float viewport_y, unsigned flags) {
    const uint8_t *color = projection->rgba;
    float u, v;
    uint32_t offset;
    if(mesh->actor) {
        u = mesh->actor->uv[index].u;
        v = mesh->actor->uv[index].v;
        offset = mesh->actor->offsets ? mesh->actor->offsets[index] : strip_color;
    } else {
        const pvr_vertex_t *base = mesh->cache->vertices + index;
        u = base->u;
        v = base->v;
        offset = base->oargb;
    }
    return (pvr_vertex_t){
        .flags = flags, .x = projection->screen[0],
        .y = projection->screen[1] + viewport_y, .z = projection->q,
        .u = u, .v = v,
        .argb = (uint32_t)color[3] << 24 | (uint32_t)color[0] << 16 |
                (uint32_t)color[1] << 8 | color[2],
        .oargb = (offset & 0x00ffffffu) | (uint32_t)(255u - projection->fog) << 24,
    };
}

static bool frame_valid(const dotr_retained_field_mesh_t *mesh,
                        const dotr_model_vertex_t *vertices, const bool *visible,
                        const pvr_poly_hdr_t *const *materials, void *output,
                        size_t capacity, const size_t *written) {
    if(!mesh || (!mesh->cache && !mesh->actor) || !vertices || !visible || !materials || !output || !written ||
       ((uintptr_t)output & 31u) || (*written & 31u) || *written > capacity)
        return false;
    for(size_t i = 0; i < dotr_mesh_strips(mesh); ++i) {
        if(!materials[i])
            return false;
    }
    return true;
}

typedef struct {
    dotr_field_packet_buffer_t buffer;
    const pvr_poly_hdr_t *active;
} field_writer_t;

static bool buffer_valid(const dotr_field_packet_buffer_t *buffer) {
    return buffer && buffer->packets && buffer->bytes <= buffer->capacity &&
           !(((uintptr_t)buffer->packets | buffer->bytes) & 31u);
}

static uint32_t add_rgb(uint32_t color, uint32_t add) {
    uint32_t result = color & 0xff000000u; /* vertex fog */
    for(unsigned shift = 0; shift < 24; shift += 8) {
        unsigned sum = ((color >> shift) & 255u) + ((add >> shift) & 255u);
        result |= (sum > 255 ? 255 : sum) << shift;
    }
    return result;
}

/* In an ordered pass, 1 - clamp((1 - dst) + src) implements a
 * saturating subtraction. Surround only the visible subtractive prefix. */
static int invert_destination(field_writer_t *w, const pvr_poly_hdr_t *header, bool measure) {
    dotr_field_packet_buffer_t *b = &w->buffer;
    if(b->capacity - b->bytes < 5*32) return -ENOSPC;
    if(!measure) {
        uint8_t *dst = (uint8_t *)b->packets + b->bytes;
        memcpy(dst, header, 32);
        for(unsigned i=0; i<4; ++i) {
            pvr_vertex_t v = {.flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=i&1 ? 640 : 0, .y=i&2 ? 480 : 0, .z=1, .argb=0xffffffff};
            memcpy(dst+32*(1+i), &v, 32);
        }
    }
    b->bytes += 5*32;
    w->active = NULL;
    return 0;
}

/* Reject only by a shared outside half-plane. Offscreen endpoints can
 * still span the whole screen. Compare final TA coordinates, including
 * the display inset, and retain triangles touching the boundary. */
static inline unsigned outside(const dotr_model_vertex_t *p, float viewport_y) {
    float x = p->screen[0], y = p->screen[1] + viewport_y;
    return (x < 0) | ((x > 640) << 1) | ((y < 0) << 2) | ((y > 480) << 3);
}

static bool offscreen(const dotr_model_vertex_t *v, const uint16_t *index, float viewport_y) {
    unsigned mask = outside(&v[index[0]], viewport_y);
    if(mask) mask &= outside(&v[index[1]], viewport_y);
    return mask && (mask & outside(&v[index[2]], viewport_y));
}

/* Authored MODULATE uses 128 for unity, PVR uses 255. Double the
 * low seven bits and saturate each high lane without touching alpha. */
static inline uint32_t stage_modulate(uint32_t argb) {
    uint32_t high = (argb & 0x00808080u) >> 7;
    return (argb & 0xff000000u) | ((argb & 0x007f7f7fu) << 1) | (high * 255u);
}

/* Keep the regular field path free of mixed-material corner work. */
static inline __attribute__((always_inline)) int emit_lists(const dotr_retained_field_mesh_t *mesh,
                      const dotr_model_vertex_t *vertices, const bool *visible,
                      const pvr_poly_hdr_t *const *materials,
                      float viewport_y,
                      dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout,
                      dotr_field_packet_buffer_t *sorted, const dotr_field_mixed_t *mixed,
                      bool measure, bool stage, const dotr_field_trail_t *style) {
    _Static_assert(sizeof(pvr_poly_hdr_t) == sizeof(pvr_vertex_t), "32-byte TA packet");
    field_writer_t writers[3] = {{.buffer = *opaque}};
    if(sorted)
        writers[2].buffer = *sorted;
    if(cutout)
        writers[1].buffer = *cutout;

    unsigned sheet = 0;
    const dotr_sheet_state_t *state = mixed ? mixed->program : NULL;
    bool inverted = false;
    size_t run = 0;
    for(size_t strip = 0; strip < dotr_mesh_strips(mesh); ++strip) {
        if(mixed && inverted && strip == mixed->subtract_end) {
            if(invert_destination(&writers[2], mixed->invert, measure)) return -ENOSPC;
            inverted = false;
        }
        size_t first, count;
        uint32_t strip_color;
        const uint16_t *indices;
        if(mesh->actor) {
            const dotr_actor_strip_t *record = mesh->actor->strips + strip;
            first = record->first;
            count = record->count;
            strip_color = record->alpha_rgb;
            indices = mesh->actor->indices + first;
        } else {
            const pvr_chunk_cached_strip_t *record = mesh->cache->strips + strip;
            first = record->first_vertex;
            count = record->vertex_count;
            strip_color = record->state.diffuse_argb;
            indices = mesh->cache->source_indices + first;
        }
        const pvr_poly_hdr_t *header = materials[strip];
        const bool modulate = stage && header->m0.txr_en &&
            (header->m2.shading == PVR_TXRENV_MODULATE || header->m2.shading == PVR_TXRENV_MODULATEALPHA);
        const bool blend = (sorted || style) && header->m0.list_type == PVR_LIST_TR_POLY;
        const dotr_field_uv_range_t *moving = NULL;
        float scale_u = 1;
        dotr_field_uv_range_t chosen;
        if(state) {
            const dotr_sheet_program_t *p = state->program;
            while(run < p->span_count && strip >= p->spans[run].end) ++run;
            if(run < p->span_count && strip >= p->spans[run].first) {
                unsigned g = p->spans[run].group;
                chosen = (dotr_field_uv_range_t){.du=state->uv[g].du,.dv=state->uv[g].dv,
                                                  .scale_v=state->uv[g].v};
                scale_u = state->uv[g].u;
                moving = &chosen;
            }
        } else if(mixed) {
            while(sheet < 3 && mixed->sheets[sheet].end && strip >= mixed->sheets[sheet].end)
                ++sheet;
            const dotr_field_uv_range_t *s = &mixed->sheets[sheet];
            if(strip >= s->first && strip < s->end)
                moving = s;
        }
        field_writer_t *writer = &writers[blend && sorted ? 2 : (cutout && header->m0.list_type == PVR_LIST_PT_POLY)];
        dotr_field_packet_buffer_t *buffer = &writer->buffer;
        uint8_t *packets = buffer->packets;
        for(size_t begin = 0; begin < count;) {
            if(!visible[indices[begin]]) {
                ++begin;
                continue;
            }
            size_t end = begin + 1;
            while(end < count && visible[indices[end]])
                ++end;
            const size_t next = end + (end < count);
            if(mixed && mixed->trim_display) {
                /* Never split a run or increase its packet count. The
                 * existing odd-start correction preserves source winding. */
                while(end - begin >= 3 && offscreen(vertices, indices + begin, viewport_y))
                    ++begin;
                while(end - begin > 3 && offscreen(vertices, indices + end - 3, viewport_y))
                    --end;
            }
            if(end - begin >= 3) {
                /* Beginning at an odd source corner needs one degenerate
                 * triangle to preserve every surviving triangle's winding. */
                if(mixed && strip < mixed->subtract_end && !inverted) {
                    if(invert_destination(&writers[2], mixed->invert, measure)) return -ENOSPC;
                    inverted = true;
                }
                const size_t parity = begin & 1u;
                const size_t packet_count = end - begin + parity + (header != writer->active);
                if(packet_count > (buffer->capacity - buffer->bytes) / sizeof(pvr_vertex_t))
                    return -ENOSPC;
                if(measure) {
                    buffer->bytes += packet_count * sizeof(pvr_vertex_t);
                    writer->active = header;
                    begin = next;
                    continue;
                }
                if(header != writer->active) {
                    if(style) {
                        pvr_poly_hdr_t trail = *header;
                        trail.m0.list_type = PVR_LIST_TR_POLY;
                        trail.m1.depth_write_dis = true;
                        trail.m2.alpha = true;
                        trail.m2.blend_src = PVR_BLEND_SRCALPHA;
                        trail.m2.blend_dst = style->mode==1 ? PVR_BLEND_ONE : PVR_BLEND_INVSRCALPHA;
                        if(style->mode==2) {
                            trail.m2.blend_src = PVR_BLEND_ZERO;
                            trail.m2.blend_dst = PVR_BLEND_INVDESTCOLOR;
                        } else if(style->mode==3) {
                            trail.m2.blend_dst = PVR_BLEND_ZERO;
                        }
                        if(trail.m0.txr_en) {
                            trail.m2.shading = PVR_TXRENV_MODULATEALPHA;
                            trail.m2.txralpha_dis = header->m0.list_type == PVR_LIST_OP_POLY;
                        }
                        memcpy(packets + buffer->bytes, &trail, sizeof(trail));
                    } else if(mixed && mixed->additive) {
                        pvr_poly_hdr_t tinted = *header;
                        tinted.m0.oargb_en = true;
                        memcpy(packets + buffer->bytes, &tinted, sizeof(tinted));
                    } else
                        memcpy(packets + buffer->bytes, header, sizeof(*header));
                    buffer->bytes += sizeof(*header);
                    writer->active = header;
                }
                for(size_t corner = begin - parity; corner < end; ++corner) {
                    const size_t source = corner < begin ? begin : corner;
                    pvr_vertex_t packet = make_vertex(mesh, first + source, strip_color,
                        &vertices[indices[source]], viewport_y,
                        corner + 1 == end ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX);
                    if(modulate)
                        packet.argb = stage_modulate(packet.argb);
                    if(blend)
                        packet.argb = (packet.argb & 0xffffffu) | (strip_color & 0xff000000u);
                    if(style) {
                        unsigned a = blend ? packet.argb >> 24 : 255;
                        a = (a * style->rgba[3] + 64) >> 7;
                        if(a>255) a=255;
                        unsigned color=a<<24;
                        for(unsigned ch=0;ch<3;++ch) {
                            unsigned shift=16-8*ch;
                            unsigned value=(((packet.argb>>shift)&255)*style->rgba[ch]+64)>>7;
                            if(style->mode==2) value=(value*a+127)/255;
                            color|=(value>255 ? 255 : value)<<shift;
                        }
                        packet.argb=color;
                    }
                    if(mixed && mixed->additive)
                        packet.oargb = add_rgb(packet.oargb, mixed->additive);
                    if(moving) {
                        packet.u = packet.u * scale_u + moving->du;
                        packet.v = packet.v * moving->scale_v + moving->dv;
                    }
                    memcpy(packets + buffer->bytes, &packet, sizeof(packet));
                    buffer->bytes += sizeof(packet);
                }
            }
            begin = next;
        }
    }
    opaque->bytes = writers[0].buffer.bytes;
    if(cutout)
        cutout->bytes = writers[1].buffer.bytes;
    if(sorted)
        sorted->bytes = writers[2].buffer.bytes;
    return 0;
}

static int emit_bound(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout) {
    return emit_lists(mesh, vertices, visible, materials, viewport_y, opaque, cutout, NULL, NULL, false, false, 0);
}

int dotr_retained_field_emit_trail(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_trail_t *style, dotr_field_packet_buffer_t *ordered, size_t *required) {
    if(!ordered || !required || !style || style->mode>3 || !frame_valid(mesh,vertices,visible,materials,ordered->packets,
                                             ordered->capacity,&ordered->bytes)) return -EINVAL;
    if(!style->rgba[3]) return 0;
    /* Only measure if the full mesh might exceed the remaining span. */
    if(dotr_mesh_packets(mesh) > (ordered->capacity-ordered->bytes)/32u) {
        dotr_field_packet_buffer_t measure={ordered->packets,SIZE_MAX,0};
        int rc=emit_lists(mesh,vertices,visible,materials,viewport_y,&measure,NULL,NULL,&style->mixed,
                          true,false,style);
        if(rc) return rc;
        if(measure.bytes>ordered->capacity-ordered->bytes) {
            *required=measure.bytes;
            return -ENOSPC;
        }
    }
    return emit_lists(mesh,vertices,visible,materials,viewport_y,ordered,NULL,NULL,&style->mixed,
                      false,false,style);
}

int dotr_retained_stage_emit_split(const dotr_retained_field_mesh_t *mesh,
                                  const dotr_model_vertex_t *vertices, const bool *visible,
                                  const pvr_poly_hdr_t *const *materials, float viewport_y,
                                  dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout) {
    if(!buffer_valid(opaque) || (cutout && !buffer_valid(cutout)))
        return -EINVAL;
    return emit_lists(mesh, vertices, visible, materials, viewport_y, opaque, cutout, NULL, NULL, false, true, 0);
}

int dotr_retained_field_emit_mixed(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_mixed_t *mixed, dotr_field_packet_buffer_t *opaque,
    dotr_field_packet_buffer_t *cutout, dotr_field_packet_buffer_t *sorted) {
    return dotr_retained_field_emit_actor(mesh, vertices, visible, materials, viewport_y, mixed,
                                          opaque, cutout, sorted, NULL);
}

static void shift_prefix(dotr_field_packet_buffer_t *span, size_t distance) {
    if(!distance) return;
    uint8_t *dst = (uint8_t *)span->packets - distance;
    dotr_packet_move(dst, span->packets, span->bytes);
    span->packets = dst;
}

int dotr_retained_field_emit_actor(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_mixed_t *mixed, dotr_field_packet_buffer_t *opaque,
    dotr_field_packet_buffer_t *cutout, dotr_field_packet_buffer_t *sorted,
    dotr_field_packet_buffer_t *ordered) {
    if(!buffer_valid(opaque) || !buffer_valid(cutout) || !buffer_valid(sorted) ||
       !mixed || (mixed->subtract_end && (!mixed->invert || mixed->subtract_end >= dotr_mesh_strips(mesh))))
        return -EINVAL;
    for(unsigned i = 0; i < 4; ++i) {
        const dotr_field_uv_range_t *s = &mixed->sheets[i];
        if(s->first > s->end || s->end > dotr_mesh_strips(mesh) ||
           (i && s->end && (!mixed->sheets[i-1].end || s->first < mixed->sheets[i-1].end)))
            return -EINVAL;
    }
    /* A clipped run's parity vertex replaces a rejected corner. One
     * header per strip bounds the rest. Count exact visible packets only
     * if this bound threatens the split, without replaying the draw. */
    bool move_cutout = ordered && buffer_valid(ordered) &&
        (uint8_t *)sorted->packets + sorted->capacity == ordered->packets &&
        (uint8_t *)ordered->packets + ordered->capacity == cutout->packets;
    const bool move_blend = mixed->borrow_opaque &&
        dotr_mesh_packets(mesh) + (mixed->invert ? 10 : 0) >
            (sorted->capacity - sorted->bytes) / 32;
    if((move_cutout || move_blend) &&
       (uint8_t *)opaque->packets + opaque->capacity == sorted->packets) {
        dotr_field_packet_buffer_t op = *opaque, pt = *cutout, tr = *sorted;
        if(move_cutout) pt.capacity = SIZE_MAX;
        if(mixed->borrow_opaque) tr.capacity = SIZE_MAX;
        int rc = emit_lists(mesh, vertices, visible, materials, viewport_y, &op, &pt, &tr, mixed, true, false, 0);
        if(rc < 0) return rc;
        const size_t punch = pt.bytes > cutout->capacity ? pt.bytes - cutout->capacity : 0;
        const size_t blend = tr.bytes > sorted->capacity ? tr.bytes - sorted->capacity : 0;
        const size_t free_bytes = opaque->capacity - op.bytes;
        if(punch > free_bytes || blend > free_bytes - punch) return -ENOSPC;
        /* Move left in address order only after the whole mesh fits.
         * No material, projection or game-clock callback is repeated. */
        opaque->capacity -= punch + blend;
        shift_prefix(sorted, punch + blend);
        sorted->capacity += blend;
        if(punch) {
            shift_prefix(ordered, punch);
            shift_prefix(cutout, punch);
            cutout->capacity += punch;
        }
    }
    return emit_lists(mesh, vertices, visible, materials, viewport_y, opaque, cutout, sorted, mixed, false, false, 0);
}

int dotr_retained_field_emit(const dotr_retained_field_mesh_t *mesh,
                             const dotr_model_vertex_t *vertices, const bool *visible,
                             const pvr_poly_hdr_t *const *materials,
                             float viewport_y,
                             void *output, size_t capacity, size_t *written) {
    if(!frame_valid(mesh, vertices, visible, materials, output, capacity, written))
        return -EINVAL;
    dotr_field_packet_buffer_t span = {output, capacity, *written};
    const int status = emit_bound(mesh, vertices, visible, materials, viewport_y,
                                  &span, NULL);
    if(!status)
        *written = span.bytes;
    return status;
}

int dotr_retained_field_emit_prepared(const dotr_retained_field_mesh_t *mesh,
                                     const dotr_model_vertex_t *vertices, const bool *visible,
                                     const pvr_poly_hdr_t *const *materials, float viewport_y,
                                     void *output, size_t capacity, size_t *written) {
    if(!written)
        return -EINVAL;
    dotr_field_packet_buffer_t span = {output, capacity, *written};
    const int status = dotr_retained_field_emit_split(mesh, vertices, visible, materials, viewport_y,
                                                     &span, NULL);
    if(!status)
        *written = span.bytes;
    return status;
}

int dotr_retained_field_emit_split(const dotr_retained_field_mesh_t *mesh,
                                   const dotr_model_vertex_t *vertices, const bool *visible,
                                   const pvr_poly_hdr_t *const *materials, float viewport_y,
                                   dotr_field_packet_buffer_t *opaque,
                                   dotr_field_packet_buffer_t *cutout) {
    if(!buffer_valid(opaque) || (cutout && !buffer_valid(cutout)))
        return -EINVAL;
    return emit_bound(mesh, vertices, visible, materials, viewport_y, opaque, cutout);
}

int dotr_retained_field_capture(const dotr_retained_field_mesh_t *mesh, unsigned slot,
                                const pvr_poly_hdr_t *const *materials,
                                dotr_field_project_t project, void *context,
                                dotr_model_vertex_t *projected, bool *visible,
                                float viewport_y,
                                void *output, size_t capacity, size_t *written) {
    if(!project || !frame_valid(mesh, projected, visible, materials, output, capacity, written))
        return -EINVAL;
    dotr_field_placement_t placements[DOTR_FIELD_CAPACITY];
    const int count = dotr_duel_capture_base_field(placements, DOTR_FIELD_CAPACITY);
    if(count < 0)
        return -ENOTSUP;
    for(int i = 0; i < count; ++i) {
        if(placements[i].model_slot != slot)
            return -ENOTSUP;
    }

    dotr_field_packet_buffer_t span = {output, capacity, *written};
    for(int i = 0; i < count; ++i) {
        int status = project(&placements[i], projected, visible, context);
        if(status < 0)
            return status;
        status = emit_bound(mesh, projected, visible, materials,
                            viewport_y, &span, NULL);
        if(status < 0)
            return status;
    }
    *written = span.bytes;
    return 0;
}
