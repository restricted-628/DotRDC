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

/* SH-4 can copy the unchanged float bits with displaced MOV.L loads and
 * stores. Only the viewport adjustment needs a floating-point add. */
typedef uint32_t __attribute__((may_alias)) packet_word_t;
_Static_assert(sizeof(float) == sizeof(packet_word_t) &&
               _Alignof(float) >= _Alignof(packet_word_t), "aligned packet words");

static inline __attribute__((always_inline)) void copy_float_word(float *dst, const float *src) {
    *(packet_word_t *)dst = *(const packet_word_t *)src;
}

static inline __attribute__((always_inline)) void pack_vertex(pvr_vertex_t *packet,
        const dotr_model_vertex_t *projection, float viewport_y, unsigned flags,
        float u, float v, uint32_t offset) {
    /* RGBA bytes form ABGR on SH-4. Exchange red and blue in one
     * aligned word; leave green and alpha in their original lanes. */
    _Static_assert(offsetof(dotr_model_vertex_t, rgba) % 4 == 0, "aligned projected color");
    const uint32_t color = *(const packet_word_t *)projection->rgba;
    const uint32_t swap = (color ^ (color >> 16)) & 0xffu;
    packet->flags = flags;
    packet->y = projection->screen[1] + viewport_y;
    copy_float_word(&packet->x, &projection->screen[0]);
    copy_float_word(&packet->z, &projection->q);
    copy_float_word(&packet->u, &u);
    copy_float_word(&packet->v, &v);
    packet->argb = color ^ swap ^ (swap << 16);
    packet->oargb = (offset & 0x00ffffffu) | (~(uint32_t)projection->fog << 24);
}

static void write_vertex(pvr_vertex_t *packet, const dotr_retained_field_mesh_t *mesh,
                         size_t index, uint32_t strip_color, const dotr_model_vertex_t *projection,
                         float viewport_y, unsigned flags) {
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
    pack_vertex(packet, projection, viewport_y, flags, u, v, offset);
}

/* Once a plain actor run has passed clipping and capacity checks, advance
 * its TA destination directly. Odd runs need one copy of the first vertex
 * to retain winding. The final real corner alone ends the strip. */
static inline __attribute__((always_inline)) void pack_actor_run(
        const uint32_t *offsets, pvr_vertex_t *dst, const dotr_actor_geometry_t *actor,
        const dotr_model_vertex_t *vertices, size_t first, size_t count,
        size_t parity, float viewport_y, uint32_t strip_color) {
    const uint16_t *indices = actor->indices + first;
    const dotr_actor_uv_t *uv = actor->uv + first;

    pvr_vertex_t *out = dst + parity;
    for(size_t i = 0; i < count; ++i) {
        const uint32_t rgb = offsets ? offsets[first+i] : strip_color;
        pack_vertex(out+i, vertices + indices[i], viewport_y, PVR_CMD_VERTEX,
                    uv[i].u, uv[i].v, rgb);
    }
    if(parity) *dst = *out;
    out[count-1].flags = PVR_CMD_VERTEX_EOL;
}

static void write_actor_run(pvr_vertex_t *dst, const dotr_actor_geometry_t *actor,
        const dotr_model_vertex_t *vertices, size_t first, size_t count,
        size_t parity, float viewport_y, uint32_t strip_color) {
    /* Select uniform or per-corner offset color once per run. */
    if(actor->offsets)
        pack_actor_run(actor->offsets, dst, actor, vertices, first, count, parity, viewport_y, strip_color);
    else
        pack_actor_run(NULL, dst, actor, vertices, first, count, parity, viewport_y, strip_color);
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
    /* Sum seven low bits independently. Saturate lanes with two high
     * bits, or one high bit plus a carry. Offset alpha holds vertex fog. */
    const uint32_t low = (color & 0x007f7f7fu) + (add & 0x007f7f7fu);
    const uint32_t high = (color ^ add) & 0x00808080u;
    const uint32_t carry = ((color & add) | (low & high)) & 0x00808080u;
    return (color & 0xff000000u) | (low ^ high) | ((carry >> 7) * 255u);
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

/* Walk from either end of an accepted run. Adjacent triangles share
 * two indices. Classify each new corner once and stop as soon as the
 * shared edge alone rules out a common rejection plane. */
static inline size_t trim_end(const dotr_model_vertex_t *vertices, const uint16_t *index,
                              int step, size_t limit, float viewport_y) {
    unsigned a = outside(vertices + *index, viewport_y);
    if(!a) return 0;
    index += step;
    unsigned b = outside(vertices + *index, viewport_y);
    size_t skipped = 0;
    while((a & b) && skipped < limit) {
        index += step;
        unsigned c = outside(vertices + *index, viewport_y);
        if(!(a & b & c)) break;
        ++skipped;
        a = b;
        b = c;
    }
    return skipped;
}

/* Authored MODULATE uses 128 for unity, PVR uses 255. Double the
 * low seven bits and saturate each high lane without touching alpha. */
static inline uint32_t stage_modulate(uint32_t argb) {
    uint32_t high = (argb & 0x00808080u) >> 7;
    return (argb & 0xff000000u) | ((argb & 0x007f7f7fu) << 1) | (high * 255u);
}

/* Cached terrain has immutable UVs and per-corner offset color.
 * Material selection and winding correction apply to a complete run. */
static void write_stage_run(pvr_vertex_t *dst, const pvr_vertex_t *base,
        const dotr_model_vertex_t *vertices, const uint16_t *indices,
        size_t count, size_t parity, float viewport_y, bool modulate) {
    pvr_vertex_t *out = dst + parity;
    for(size_t i = 0; i < count; ++i) {
        pack_vertex(out+i, vertices + indices[i], viewport_y, PVR_CMD_VERTEX,
                    base[i].u, base[i].v, base[i].oargb);
        if(modulate)
            out[i].argb = stage_modulate(out[i].argb);
    }
    if(parity) *dst = *out;
    out[count-1].flags = PVR_CMD_VERTEX_EOL;
}

/* Keep the regular field path free of mixed-material corner work. */
typedef struct {
    const dotr_actor_atlas_t *atlas;
    const uint8_t *views;
    float scale, su, sv;
} atlas_mapping_t;

static inline __attribute__((always_inline)) int emit_lists(const dotr_retained_field_mesh_t *mesh,
                      const dotr_model_vertex_t *vertices, const bool *visible, bool all_visible,
                      const pvr_poly_hdr_t *const *materials,
                      float viewport_y,
                      dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout,
                      dotr_field_packet_buffer_t *sorted, const dotr_field_mixed_t *mixed,
                      bool measure, bool stage, const dotr_field_trail_t *style,
                      const atlas_mapping_t *mapping) {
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
            if(!count) continue; /* Empty board LOD slot preserves authored UV boundaries. */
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
        bool transpose = false;
        if(mapping) {
            const dotr_actor_atlas_t *atlas = mapping->atlas;
            while(run < atlas->span_count && strip >= atlas->spans[run].end) ++run;
            if(run < atlas->span_count && strip >= atlas->spans[run].first) {
                const unsigned group = atlas->spans[run].group;
                const dotr_actor_uv_view_t *cell = atlas->views + mapping->views[group];
                chosen = (dotr_field_uv_range_t){.du = cell->u * mapping->scale,
                    .dv = cell->v * mapping->scale, .scale_v = mapping->sv};
                scale_u = mapping->su;
                transpose = cell->transpose;
                moving = &chosen;
            }
        } else if(state) {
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
            size_t end = count;
            if(!all_visible) {
                if(!visible[indices[begin]]) {
                    ++begin;
                    continue;
                }
                end = begin + 1;
                while(end < count && visible[indices[end]])
                    ++end;
            }
            const size_t next = end + (end < count);
            if(mixed && mixed->trim_display) {
                /* Never split a run or increase its packet count. The
                 * existing odd-start correction preserves source winding. */
                if(end - begin >= 3)
                    begin += trim_end(vertices, indices + begin, 1, end - begin - 2, viewport_y);
                if(end - begin > 3)
                    end -= trim_end(vertices, indices + end - 1, -1, end - begin - 3, viewport_y);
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
                if(stage && !mesh->actor) {
                    write_stage_run((void *)(packets + buffer->bytes),
                                    mesh->cache->vertices + first + begin, vertices,
                                    indices + begin, end - begin, parity, viewport_y, modulate);
                    buffer->bytes += (end - begin + parity) * sizeof(pvr_vertex_t);
                    begin = next;
                    continue;
                }
                const uint32_t tint = mixed ? mixed->additive : 0;
                if(mesh->actor && !modulate && !blend && !style && !moving &&
                   (!tint || !mesh->actor->offsets)) {
                    /* A uniform offset can be saturated once for the entire
                     * run. The writer still installs each vertex's own fog. */
                    const uint32_t rgb = tint ? add_rgb(strip_color, tint) : strip_color;
                    write_actor_run((void *)(packets + buffer->bytes), mesh->actor, vertices,
                                    first + begin, end - begin, parity, viewport_y, rgb);
                    buffer->bytes += (end - begin + parity) * sizeof(pvr_vertex_t);
                    begin = next;
                    continue;
                }
                for(size_t corner = begin - parity; corner < end; ++corner) {
                    const size_t source = corner < begin ? begin : corner;
                    /* Capacity and winding are settled for this run. Build
                     * directly in the aligned TA span, not a stack copy. */
                    pvr_vertex_t *packet = (void *)(packets + buffer->bytes);
                    write_vertex(packet, mesh, first + source, strip_color,
                        &vertices[indices[source]], viewport_y,
                        corner + 1 == end ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX);
                    if(modulate)
                        packet->argb = stage_modulate(packet->argb);
                    if(blend)
                        packet->argb = (packet->argb & 0xffffffu) | (strip_color & 0xff000000u);
                    if(style) {
                        unsigned a = blend ? packet->argb >> 24 : 255;
                        a = (a * style->rgba[3] + 64) >> 7;
                        if(a>255) a=255;
                        unsigned color=a<<24;
                        for(unsigned ch=0;ch<3;++ch) {
                            unsigned shift=16-8*ch;
                            unsigned value=(((packet->argb>>shift)&255)*style->rgba[ch]+64)>>7;
                            if(style->mode==2) value=(value*a+127)/255;
                            color|=(value>255 ? 255 : value)<<shift;
                        }
                        packet->argb=color;
                    }
                    if(mixed && mixed->additive)
                        packet->oargb = add_rgb(packet->oargb, mixed->additive);
                    if(moving) {
                        const float u = packet->u * scale_u, v = packet->v * moving->scale_v;
                        packet->u = (transpose ? v : u) + moving->du;
                        packet->v = (transpose ? u : v) + moving->dv;
                    }
                    buffer->bytes += sizeof(*packet);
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
    return emit_lists(mesh, vertices, visible, false, materials, viewport_y, opaque, cutout, NULL, NULL, false, false, NULL, NULL);
}

/* A UV window change does not change the bound material. Keep the same
 * opaque writer across all windows, including intervening static strips. */
int dotr_actor_atlas_emit(const dotr_actor_atlas_t *atlas, const uint8_t views[2],
    const dotr_actor_surface_extent_t *source, const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, dotr_field_packet_buffer_t *opaque) {
    if(!buffer_valid(opaque))
        return -EINVAL;
    size_t end = 0;
    for(unsigned i = 0; i < atlas->span_count; ++i) {
        const dotr_actor_uv_span_t *span = atlas->spans + i;
        if(span->first < end || span->end <= span->first || span->end > dotr_mesh_strips(mesh) ||
           span->group >= 2 || views[span->group] >= atlas->view_count)
            return -EBADMSG;
        end = span->end;
    }
    const float scale = 1.0f / atlas->side;
    const atlas_mapping_t mapping = {atlas, views, scale, source->width * scale, source->height * scale};
    return emit_lists(mesh, vertices, visible, false, materials, viewport_y, opaque, NULL, NULL, NULL,
                      false, false, NULL, &mapping);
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
        int rc=emit_lists(mesh,vertices,visible,false,materials,viewport_y,&measure,NULL,NULL,&style->mixed,
                          true,false,style,NULL);
        if(rc) return rc;
        if(measure.bytes>ordered->capacity-ordered->bytes) {
            *required=measure.bytes;
            return -ENOSPC;
        }
    }
    return emit_lists(mesh,vertices,visible,false,materials,viewport_y,ordered,NULL,NULL,&style->mixed,
                      false,false,style,NULL);
}

int dotr_retained_stage_emit_split(const dotr_retained_field_mesh_t *mesh,
                                  const dotr_model_vertex_t *vertices, const bool *visible,
                                  const pvr_poly_hdr_t *const *materials, float viewport_y,
                                  dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout) {
    if(!buffer_valid(opaque) || (cutout && !buffer_valid(cutout)))
        return -EINVAL;
    return emit_lists(mesh, vertices, visible, false, materials, viewport_y, opaque, cutout, NULL, NULL, false, true, NULL, NULL);
}

int dotr_retained_field_emit_mixed(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_mixed_t *mixed, dotr_field_packet_buffer_t *opaque,
    dotr_field_packet_buffer_t *cutout, dotr_field_packet_buffer_t *sorted) {
    return dotr_retained_field_emit_actor(mesh, vertices, visible, materials, viewport_y, mixed,
                                          opaque, cutout, sorted, NULL, NULL);
}

static void shift_prefix(dotr_field_packet_buffer_t *span, size_t distance) {
    if(!distance) return;
    uint8_t *dst = (uint8_t *)span->packets - distance;
    dotr_packet_move(dst, span->packets, span->bytes);
    span->packets = dst;
}

/* A fully accepted actor with static UVs and one offset per strip does
 * not need to rediscover visible runs or select a sheet for each strip.
 * Keep independent active headers across interleaved PVR lists. */
static int emit_whole_actor(const dotr_actor_geometry_t *actor,
        const dotr_model_vertex_t *vertices, const pvr_poly_hdr_t *const *materials,
        float viewport_y, uint32_t tint, bool trim, dotr_field_packet_buffer_t *opaque,
        dotr_field_packet_buffer_t *cutout, dotr_field_packet_buffer_t *sorted) {
    field_writer_t writers[3] = {{.buffer = *opaque}, {.buffer = *cutout}, {.buffer = *sorted}};
    for(size_t i = 0; i < actor->strip_count; ++i) {
        const dotr_actor_strip_t *strip = actor->strips + i;
        size_t first = strip->first, count = strip->count, parity = 0;
        if(count < 3)
            continue;
        if(trim) {
            const uint16_t *start = actor->indices + first;
            const size_t skip = trim_end(vertices, start, 1, count - 2, viewport_y);
            count -= skip;
            if(count < 3) continue;
            first += skip;
            parity = skip & 1u;
            if(count > 3)
                count -= trim_end(vertices, actor->indices + first + count - 1,
                                  -1, count - 3, viewport_y);
        }
        const pvr_poly_hdr_t *header = materials[i];
        const bool blend = header->m0.list_type == PVR_LIST_TR_POLY;
        field_writer_t *writer = writers + (blend ? 2 : header->m0.list_type == PVR_LIST_PT_POLY);
        dotr_field_packet_buffer_t *buffer = &writer->buffer;
        const bool change = writer->active != header;
        const size_t bytes = (count + parity + change) * sizeof(pvr_vertex_t);
        if(bytes > buffer->capacity - buffer->bytes)
            return -ENOSPC;
        uint8_t *dst = (uint8_t *)buffer->packets + buffer->bytes;
        buffer->bytes += bytes;
        if(change) {
            pvr_poly_hdr_t bound = *header;
            if(tint)
                bound.m0.oargb_en = true;
            memcpy(dst, &bound, sizeof(bound));
            dst += sizeof(bound);
            writer->active = header;
        }
        const uint32_t color = strip->alpha_rgb;
        const uint32_t offset = tint ? add_rgb(color, tint) : color;
        const uint16_t *indices = actor->indices + first;
        const dotr_actor_uv_t *uv = actor->uv + first;
        pvr_vertex_t *out = (void *)dst;
        if(!blend) {
            pack_actor_run(NULL, out, actor, vertices, first, count, parity, viewport_y, offset);
            continue;
        }
        for(unsigned j = 0; j < count; ++j) {
            pack_vertex(out + j, vertices + indices[j], viewport_y, PVR_CMD_VERTEX,
                        uv[j].u, uv[j].v, offset);
            out[j].argb = (out[j].argb & 0xffffffu) | (color & 0xff000000u);
        }
        out[count - 1].flags = PVR_CMD_VERTEX_EOL;
    }
    opaque->bytes = writers[0].buffer.bytes;
    cutout->bytes = writers[1].buffer.bytes;
    sorted->bytes = writers[2].buffer.bytes;
    return 0;
}

int dotr_retained_field_emit_actor(const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, const dotr_field_mixed_t *mixed, dotr_field_packet_buffer_t *opaque,
    dotr_field_packet_buffer_t *cutout, dotr_field_packet_buffer_t *sorted,
    dotr_field_packet_buffer_t *ordered, const dotr_field_counts_t *full) {
    if(!buffer_valid(opaque) || !buffer_valid(cutout) || !buffer_valid(sorted) ||
       !mixed || (mixed->subtract_end && (!mixed->invert || mixed->subtract_end >= dotr_mesh_strips(mesh))))
        return -EINVAL;
    for(unsigned i = 0; i < 4; ++i) {
        const dotr_field_uv_range_t *s = &mixed->sheets[i];
        if(s->first > s->end || s->end > dotr_mesh_strips(mesh) ||
           (i && s->end && (!mixed->sheets[i-1].end || s->first < mixed->sheets[i-1].end)))
            return -EINVAL;
    }
    /* Dense actor schedules write every acceptance byte. Check them in
     * order once instead of gathering a flag for every strip corner.
     * Sparse board schedules pass no full counts and skip unused rows. */
    const bool whole = full && mesh->projected_count &&
        !memchr(visible, 0, mesh->projected_count * sizeof(*visible));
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
        /* For a complete model, binding already counted these exact runs.
         * Only a visibility break, screen trim or inversion can alter them. */
        if(whole && !mixed->trim_display && !mixed->invert) {
            op.bytes += 32u * full->opaque;
            pt.bytes += 32u * full->cutout;
            tr.bytes += 32u * full->blend;
            if(op.bytes > opaque->capacity || (!move_cutout && pt.bytes > cutout->capacity) ||
               (!mixed->borrow_opaque && tr.bytes > sorted->capacity))
                return -ENOSPC;
        } else {
            if(move_cutout) pt.capacity = SIZE_MAX;
            if(mixed->borrow_opaque) tr.capacity = SIZE_MAX;
            int rc = emit_lists(mesh, vertices, visible, whole, materials, viewport_y, &op, &pt, &tr, mixed, true, false, NULL, NULL);
            if(rc < 0) return rc;
        }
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
    if(whole && mesh->actor && !mesh->actor->offsets && !mixed->sheets[0].end &&
       !mixed->program && !mixed->invert &&
       (!mixed->trim_display || (!full->blend && !full->cutout)))
        return emit_whole_actor(mesh->actor, vertices, materials, viewport_y, mixed->additive,
                                mixed->trim_display, opaque, cutout, sorted);
    return emit_lists(mesh, vertices, visible, whole, materials, viewport_y,
                      opaque, cutout, sorted, mixed, false, false, NULL, NULL);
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
