#include "practice_c557.h"
#include "practice_effect_order.h"
#include "duel_fx_ranges.h"
#include "duel_hit_range.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

static dotr_practice_c557_t *active;

static void bind_material(pvr_poly_hdr_t *out, const pvr_txr_surface_t *atlas,
                          uint32_t format, pvr_filter_mode_t filter, bool near_over) {
    pvr_poly_cxt_t c;
    if(atlas) {
        if(atlas->format == PVR_TXR_SURFACE_PAL8BPP)
            format |= PVR_TXRFMT_8BPP_PAL(DOTR_DUEL_FX_PALETTE_BANK);
        pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, format,
                        atlas->width, atlas->height, atlas->vram, filter);
        c.txr.env = PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp = PVR_UVCLAMP_UV;
    } else {
        pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    }
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.shading = PVR_SHADE_GOURAUD;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = near_over ? PVR_DEPTHCMP_ALWAYS : PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = near_over ? PVR_BLEND_INVSRCALPHA : PVR_BLEND_ONE;
    pvr_poly_compile(out, &c);
}

int dotr_practice_c557_bind(dotr_practice_c557_materials_t *out, const pvr_txr_surface_t *atlas) {
    if(!out || !atlas)
        return -EINVAL;
    if(!atlas->vram || atlas->width != DOTR_DUEL_HIT_SIZE || atlas->height != DOTR_DUEL_HIT_SIZE ||
       atlas->layout != PVR_TXR_SURFACE_TWIDDLED || atlas->format != PVR_TXR_SURFACE_PAL8BPP ||
       atlas->mipmapped || atlas->byte_size != DOTR_DUEL_HIT_BYTES)
        return -EBADMSG;
    const uint32_t format = pvr_txr_surface_pvr_format(atlas);
    if(format == UINT32_MAX)
        return -EBADMSG;
    _Alignas(32) sh4der_kos_overlay_t overlay;
    static const float rect[] = {0, 16, 640, 448};
    if(sh4der_kos_overlay_prepare(&overlay) < 0 ||
       sh4der_kos_overlay_quad(&overlay, SH4DER_KOS_OVERLAY_INVERT, rect, 0xffffff * 0x1p-24f,
                                0xffffffff, &out->invert) < 0)
        return errno ? -errno : -EIO;
    bind_material(&out->rain, NULL, 0, PVR_FILTER_NONE, false);
    bind_material(&out->spark, atlas, format, PVR_FILTER_NONE, false);
    bind_material(&out->flame, atlas, format, PVR_FILTER_BILINEAR, false);
    bind_material(&out->flame_over, atlas, format, PVR_FILTER_BILINEAR, true);
    return 0;
}

#ifdef DOTR_DREAMCAST_PRACTICE_C523
int dotr_practice_c523_bind(dotr_practice_c557_materials_t *out, const pvr_txr_surface_t *atlas) {
    if(!out || !atlas) return -EINVAL;
    if(!atlas->vram || ((uintptr_t)atlas->vram & 31u) || atlas->width!=128 || atlas->height!=128 ||
       atlas->layout!=PVR_TXR_SURFACE_TWIDDLED || atlas->format!=PVR_TXR_SURFACE_ARGB1555 ||
       atlas->mipmapped || atlas->byte_size!=32768 || atlas->capacity<atlas->byte_size)
        return -EBADMSG;
    const uint32_t format=pvr_txr_surface_pvr_format(atlas);
    if(format==UINT32_MAX) return -EBADMSG;
    pvr_txr_surface_t view=*atlas;
    view.width=view.height=32;
    for(unsigned n=0;n<16;n++) {
        view.vram=(uint8_t *)atlas->vram+n*2048;
        bind_material(&out->motes[n],&view,format,PVR_FILTER_BILINEAR,false);
    }
    return 0;
}
#endif

int dotr_practice_c557_begin(dotr_practice_c557_t *out, const dotr_practice_c557_materials_t *materials,
                              dotr_field_packet_buffer_t *span, float origin_x, float origin_y) {
    if(!out || !materials || !span || !span->packets || span->bytes > span->capacity ||
       (((uintptr_t)span->packets | span->bytes) & 31u) || !isfinite(origin_x) || !isfinite(origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    out->count = 0;
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    out->anchor_bytes = out->anchor_index = 0;
    out->anchor_offset = span->bytes;
#endif
    out->error = 0;
    out->materials = materials;
    out->span = span;
    out->start = span->bytes;
    out->x = origin_x;
    out->y = origin_y;
    active = out;
    return 0;
}

#ifdef DOTR_DREAMCAST_PRACTICE_C523
/* Rotate two adjacent ranges of whole TA records without a second packet arena. */
static void reverse_records(uint8_t *lo, uint8_t *end) {
    uint8_t tmp[32];
    while((size_t)(end - lo) > sizeof(tmp)) {
        end -= sizeof(tmp);
        memcpy(tmp, lo, sizeof(tmp));
        memcpy(lo, end, sizeof(tmp));
        memcpy(end, tmp, sizeof(tmp));
        lo += sizeof(tmp);
    }
}
static void swap_runs(uint8_t *begin, size_t a, size_t b) {
    if(!a || !b) return;
    reverse_records(begin, begin+a);
    reverse_records(begin+a, begin+a+b);
    reverse_records(begin, begin+a+b);
}

int dotr_practice_c523_anchor_begin(dotr_practice_c557_t *out) {
    if(!out || active != out || out->span->bytes != out->start || out->anchor_bytes)
        return -ESTALE;
    out->anchor_index = out->count;
    out->span->bytes += out->count * DOTR_EFFECT_QUAD_BYTES;
    return 0;
}
int dotr_practice_c523_anchor_end(dotr_practice_c557_t *out) {
    if(!out || active != out) return -ESTALE;
    const size_t raw = out->count * DOTR_EFFECT_QUAD_BYTES;
    const size_t tail = out->start + raw;
    if(out->span->bytes < tail || out->span->bytes > out->span->capacity ||
       ((out->span->bytes - tail) & 31u))
        return -ESTALE;
    out->anchor_bytes = out->span->bytes - tail;
    swap_runs((uint8_t *)out->span->packets + out->start, raw, out->anchor_bytes);
    out->anchor_offset = out->start;
    out->start += out->anchor_bytes;
    out->span->bytes = out->start;
    return 0;
}
#endif

static uint32_t vertex_gain(unsigned gain) {
    return (gain * 255 + 64) >> 7;
}

static void rain_vertices(pvr_vertex_t *v, const dotr_practice_c557_t *out,
                          const dotr_c557_draw_t *draw) {
    const int dx = (int)draw->x[1] - draw->x[0], dy = (int)draw->y[1] - draw->y[0];
    /* A GS line covers one minor-axis pixel. Expand it to a screen
     * strip without changing the captured endpoint depth or gradient. */
    const bool horizontal = abs(dx) >= abs(dy);
    const uint32_t alpha = vertex_gain(draw->gain) << 24;
    const uint32_t rgb = (uint32_t)draw->r << 16 | (uint32_t)draw->g << 8 | draw->b;
    for(unsigned i = 0; i < 4; ++i) {
        const unsigned at = i >> 1;
        const float offset = i & 1 ? 0.5f : -0.5f;
        v[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = draw->x[at] * 0x1p-4f - out->x + (horizontal ? 0.0f : offset),
            .y = draw->y[at] * 0x1p-4f - out->y + (horizontal ? offset : 0.0f),
            .z = 1.0f / draw->w[at], .argb = alpha | (at ? rgb : 0),
        };
    }
}

static void texture_vertices(pvr_vertex_t *v, const dotr_practice_c557_t *out,
                             enum dotr_c557_kind kind, const dotr_c557_draw_t *draw) {
    const bool spark = kind == DOTR_C557_SPARK;
    const bool over = kind == DOTR_C557_FLAME_OVER;
    const unsigned u0 = over ? 1 + 34 * (draw->cell % 3) : spark ? 69 : (draw->cell == 7 ? 1 : 103);
    const unsigned v0 = over ? 1 + 34 * (draw->cell / 3) : spark ? 69 : (draw->cell == 7 ? 103 : 1 + 18 * draw->cell);
    const bool motes = kind >= DOTR_C523_TRAIL0;
    const unsigned edge = spark || over ? 31 : 15;
    const uint32_t color = vertex_gain(draw->gain) << 24 | vertex_gain(draw->r) << 16 |
                           vertex_gain(draw->g) << 8 | vertex_gain(draw->b);
    for(unsigned i = 0; i < 4; ++i) {
        v[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = draw->x[i] * 0x1p-4f - out->x, .y = draw->y[i] * 0x1p-4f - out->y,
            .z = over ? 0xffffff * 0x1p-24f : 1.0f / draw->w[i],
            .u = motes ? (i & 1 ? (kind < DOTR_C523_MOTE0 ? 23 : 31) * 0x1p-5f : 0) :
                (u0 + (i & 1 ? edge : 0)) * (1.0f / DOTR_DUEL_HIT_SIZE),
            .v = motes ? (i & 2 ? 31 * 0x1p-5f : 0) :
                (v0 + (i & 2 ? edge : 0)) * (1.0f / DOTR_DUEL_HIT_SIZE), .argb = color,
        };
    }
}

void dotr_practice_c557_draw(enum dotr_c557_kind kind, const dotr_c557_draw_t *draw) {
    dotr_practice_c557_t *out = active;
    if(!out || out->error)
        return;
    if(!draw || (unsigned)kind >= DOTR_C557_KINDS || draw->gain > 128 ||
#ifndef DOTR_DREAMCAST_PRACTICE_C523
       kind >= DOTR_C523_TRAIL0 ||
#endif
       (kind != DOTR_C557_RAIN && (draw->r > 128 || draw->g > 128 || draw->b > 128 ||
          (kind < DOTR_C523_TRAIL0 ? draw->cell >= 8 :
           draw->cell != kind - (kind < DOTR_C523_MOTE0 ? DOTR_C523_TRAIL0 : DOTR_C523_MOTE0))))) {
        out->error = -ENOTSUP;
        return;
    }
    if(!draw->gain)
        return;
    const bool rain = kind == DOTR_C557_RAIN;
    for(unsigned i = 0; i < (rain ? 2u : 4u); ++i) {
        if(!(draw->w[i] >= FLT_MIN) || !isfinite(draw->w[i])) {
            out->error = -EBADMSG;
            return;
        }
    }

    const unsigned repeats = rain ? 2 : 1;
    const size_t bytes = out->start + (out->count + repeats) * DOTR_EFFECT_QUAD_BYTES;
    if(out->count + repeats > DOTR_C557_QUADS || bytes > out->span->capacity) {
        out->error = -ENOSPC;
        return;
    }
    pvr_vertex_t *next = (void *)((uint8_t *)out->span->packets + out->start + out->count * DOTR_EFFECT_QUAD_BYTES);
    if(rain) {
        rain_vertices(next, out, draw);
        memcpy(next + 4, next, DOTR_EFFECT_QUAD_BYTES);
    } else {
        texture_vertices(next, out, kind, draw);
    }
    for(unsigned i = 0; i < repeats; ++i) {
        out->keys[out->count] = dotr_effect_ot_key(draw->order);
        out->kinds[out->count++] = kind;
    }
}

int dotr_practice_c557_finish(dotr_practice_c557_t *out, int invocation) {
    if(!out || out != active)
        return -ESTALE;
    active = NULL;
    if(invocation < 0 || out->error)
        return invocation < 0 ? invocation : out->error;
    if(out->span->bytes != out->start)
        return -ESTALE;
    if(!out->count)
        return 0;

    uint16_t order[DOTR_C557_QUADS];
    /* The keys are dead after the permutation and anchor split are known. */
    uint8_t *kinds = (uint8_t *)out->keys;
    dotr_effect_order(out->keys, out->count, order);
    unsigned cut = out->count;
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    if(out->anchor_bytes) {
        /* The private C603 OT is inserted as one item at outer key zero.
         * Only earlier-inserted zero-key particles replay after it. */
        for(unsigned i = 0; i < out->count; ++i)
            if(!out->keys[order[i]] && order[i] < out->anchor_index) { cut = i; break; }
    }
#endif
    size_t end = out->start + out->count * DOTR_EFFECT_QUAD_BYTES;
    unsigned previous = DOTR_C557_KINDS;
    for(unsigned i = 0; i < out->count; ++i) {
        const unsigned kind = kinds[i] = out->kinds[order[i]];
        if(i == cut || kind != previous) {
            end += sizeof(pvr_poly_hdr_t);
            if(kind == DOTR_C557_FLAME_SUB)
                end += 2 * sizeof(sh4der_kos_screen_packet_t);
        }
        previous = kind;
    }
    if(end > out->span->capacity)
        return -ENOSPC;

    /* Invert, add the subtractive run, invert back. With saturation
     * this is the GS destination minus source times source alpha. */
    const pvr_poly_hdr_t *headers[] = {&out->materials->rain, &out->materials->spark,
                                      &out->materials->flame, &out->materials->flame,
                                      &out->materials->flame_over};
    uint8_t *base = (uint8_t *)out->span->packets + out->start;
    uint8_t *next = (uint8_t *)out->span->packets + end;
    dotr_effect_permute_quads(base, order, out->count);
    for(unsigned i = out->count; i; --i) {
        const unsigned at = i - 1, kind = kinds[at];
        const bool subtract = kind == DOTR_C557_FLAME_SUB;
        if(subtract && (i == out->count || i == cut || kinds[i] != kind)) {
            next -= sizeof(out->materials->invert);
            memcpy(next, &out->materials->invert, sizeof(out->materials->invert));
        }
        next -= DOTR_EFFECT_QUAD_BYTES;
        memmove(next, base + at * DOTR_EFFECT_QUAD_BYTES, DOTR_EFFECT_QUAD_BYTES);
        if(!at || at == cut || kinds[at - 1] != kind) {
            next -= sizeof(pvr_poly_hdr_t);
            const pvr_poly_hdr_t *header;
#ifdef DOTR_DREAMCAST_PRACTICE_C523
            if(kind >= DOTR_C523_TRAIL0)
                header=&out->materials->motes[kind-DOTR_C523_TRAIL0];
            else
#endif
                header=headers[kind];
            memcpy(next, header, sizeof(pvr_poly_hdr_t));
            if(subtract) {
                next -= sizeof(out->materials->invert);
                memcpy(next, &out->materials->invert, sizeof(out->materials->invert));
            }
        }
    }
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    if(out->anchor_bytes) {
        /* Recount the sorted prefix only on the mixed scene. Its material runs
         * were closed above, so no subtract blend spans the borrowed card. */
        size_t prefix = cut * DOTR_EFFECT_QUAD_BYTES;
        for(unsigned i = 0; i < cut; ++i) {
            if(!i || kinds[i] != kinds[i-1])
                prefix += sizeof(pvr_poly_hdr_t) +
                    (kinds[i] == DOTR_C557_FLAME_SUB ? 2*sizeof(out->materials->invert) : 0);
        }
        swap_runs(base - out->anchor_bytes, out->anchor_bytes, prefix);
        out->anchor_offset += prefix;
    }
#endif
    out->span->bytes = end;
    return 0;
}
