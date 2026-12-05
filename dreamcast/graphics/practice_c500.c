#include "practice_c500.h"
#include "practice_effect_order.h"
#include "duel_bolt_range.h"
#include "duel_fx_ranges.h"

#include <float.h>
#include <math.h>

static dotr_practice_c500_t *active;

static void bind_particle(pvr_poly_hdr_t *out, const pvr_txr_surface_t *atlas,
                          unsigned format, pvr_filter_mode_t filter) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, format | PVR_TXRFMT_8BPP_PAL(DOTR_DUEL_FX_PALETTE_BANK),
                    atlas->width, atlas->height, atlas->vram, filter);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.shading = PVR_SHADE_GOURAUD;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_ONE;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(out, &c);
}

int dotr_practice_c500_bind(dotr_practice_c500_materials_t *out,
                             const pvr_txr_surface_t cells[2], const pvr_txr_surface_t *atlas) {
    if(!out || !atlas)
        return -EINVAL;
    if(!atlas->vram || atlas->width != DOTR_DUEL_BOLT_SIZE || atlas->height != DOTR_DUEL_BOLT_SIZE ||
       atlas->format != PVR_TXR_SURFACE_PAL8BPP || atlas->layout != PVR_TXR_SURFACE_TWIDDLED ||
       atlas->mipmapped || atlas->byte_size != DOTR_DUEL_BOLT_BYTES)
        return -EBADMSG;
    const uint32_t format = pvr_txr_surface_pvr_format(atlas);
    if(format == UINT32_MAX)
        return -EBADMSG;
    const int status = dotr_practice_c500_strip_bind(&out->strip, cells);
    if(status < 0)
        return status;
    if(sh4der_kos_overlay_prepare(&out->flash) < 0)
        return errno ? -errno : -EIO;
    dotr_practice_c500_tail_bind(&out->tail);
    bind_particle(&out->bolt, atlas, format, PVR_FILTER_BILINEAR);
    bind_particle(&out->spark, atlas, format, PVR_FILTER_NONE);
    return 0;
}

int dotr_practice_c500_begin(dotr_practice_c500_t *out,
                              const dotr_practice_c500_materials_t *materials,
                              dotr_field_packet_buffer_t *span, float x, float y,
                              const float viewport[4]) {
    if(!out || !materials)
        return -EINVAL;
    if(active)
        return -EBUSY;
    int status = dotr_practice_c500_strip_begin(&out->strip, &materials->strip, span, x, y);
    if(status < 0)
        return status;
    status = dotr_practice_c500_tail_open(&out->tail);
    if(status < 0)
        return dotr_practice_c500_strip_close(&out->strip, status);
    out->flash_span = (dotr_field_packet_buffer_t){
        (void *)&out->flash_packet, sizeof(out->flash_packet), 0,
    };
    status = dotr_practice_c500_flash_begin(&out->flash, &materials->flash, &out->flash_span, x, y, viewport);
    if(status < 0) {
        dotr_practice_c500_tail_close(&out->tail, status);
        return dotr_practice_c500_strip_close(&out->strip, status);
    }
    out->materials = materials;
    out->span = span;
    out->start = span->bytes;
    out->x = x;
    out->y = y;
    out->count = 0;
    out->error = 0;
    out->bolt_tint = false;
    active = out;
    return 0;
}

typedef struct {
    uint8_t u, v, w, h;
    bool swap, flip_v, bolt;
} crop_t;

static const crop_t crops[DOTR_C500_PARTICLE_KINDS] = {
    [DOTR_C500_BOLT0] = {1, 0, 44, 128, true, false, true},
    [DOTR_C500_BOLT1] = {47, 0, 44, 128, true, false, true},
    [DOTR_C500_RING] = {93, 1, 32, 64, true, true, false},
    [DOTR_C500_SPARK] = {93, 67, 32, 32, false, false, false},
};

void dotr_practice_c500_particle(enum dotr_c500_particle_kind kind, const dotr_c500_particle_t *draw) {
    dotr_practice_c500_t *out = active;
    if(!out || out->error)
        return;
    if(!draw || (unsigned)kind >= DOTR_C500_PARTICLE_KINDS) {
        out->error = -ENOTSUP;
        return;
    }
    unsigned gain = 0;
    for(unsigned j = 0; j < 4; ++j) {
        const float w = draw->corners[j].raw_w;
        if(!(w >= FLT_MIN) || !isfinite(w) || draw->gain[j] > 128) {
            out->error = -EBADMSG;
            return;
        }
        gain |= draw->gain[j];
    }
    if(!gain)
        return;
    const size_t end = out->start + (out->count + 1) * DOTR_EFFECT_QUAD_BYTES;
    if(out->count == DOTR_C500_PARTICLES || end > out->span->capacity) {
        out->error = -ENOSPC;
        return;
    }
    const crop_t *crop = &crops[kind];
    out->keys[out->count] = dotr_effect_ot_key(draw->order);
    /* Bolts and rings share the prepared bilinear material despite using
     * different cells. Batch consecutive instances under the same header. */
    out->kinds[out->count++] = kind == DOTR_C500_SPARK;
    out->bolt_tint |= crop->bolt;
    pvr_vertex_t *vertices = (void *)((uint8_t *)out->span->packets + end - DOTR_EFFECT_QUAD_BYTES);
    const uint32_t rgb = crop->bolt ? 0xffffffu : 0xff80ffu;
    for(unsigned j = 0; j < 4; ++j) {
        const dotr_c500_strip_corner_t *p = &draw->corners[j];
        const bool right = j & (crop->swap ? 2 : 1);
        const bool bottom = !!(j & (crop->swap ? 1 : 2)) ^ crop->flip_v;
        const unsigned alpha = (draw->gain[j] * 255 + 64) >> 7;
        vertices[j] = (pvr_vertex_t){
            .flags = j == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = p->x * 0x1p-4f - out->x, .y = p->y * 0x1p-4f - out->y, .z = 1.0f / p->raw_w,
            .u = (crop->u + right * crop->w) * (1.0f / DOTR_DUEL_BOLT_SIZE),
            .v = (crop->v + bottom * crop->h) * (1.0f / DOTR_DUEL_BOLT_SIZE),
            .argb = alpha << 24 | rgb,
        };
    }
}

enum { TAIL_KIND = 2, FLASH_KIND = 3, EARLY_COUNT = 2 + DOTR_C500_TAIL_FACES + 1 };

static int finish_early(dotr_practice_c500_t *out) {
    const unsigned strips = out->strip.count, tails = out->tail.count;
    const unsigned count = strips + tails + !!out->flash_span.bytes;
    uint16_t keys[EARLY_COUNT], order[EARLY_COUNT];
    uint8_t kinds[EARLY_COUNT], lengths[EARLY_COUNT];
    for(unsigned i = 0; i < strips; ++i) {
        keys[i] = dotr_effect_ot_key(out->strip.quads[i].order);
        kinds[i] = out->strip.quads[i].cell;
        lengths[i] = 4;
    }
    for(unsigned i = 0; i < tails; ++i) {
        keys[strips + i] = dotr_effect_ot_key(out->tail.faces[i].order);
        kinds[strips + i] = TAIL_KIND;
        lengths[strips + i] = out->tail.faces[i].vertices;
    }
    if(out->flash_span.bytes) {
        keys[strips + tails] = 0;
        kinds[strips + tails] = FLASH_KIND;
        lengths[strips + tails] = 0;
    }

    dotr_effect_order(keys, count, order);
    size_t bytes = out->flash_span.bytes;
    unsigned previous = FLASH_KIND;
    for(unsigned i = 0; i < count; ++i) {
        const unsigned entry = order[i], kind = kinds[entry];
        bytes += lengths[entry] * sizeof(pvr_vertex_t);
        if(kind != FLASH_KIND && kind != previous)
            bytes += sizeof(pvr_poly_hdr_t);
        previous = kind;
    }
    if(bytes > out->span->capacity - out->start)
        return -ENOSPC;

    uint8_t *next = (uint8_t *)out->span->packets + out->start;
    previous = FLASH_KIND;
    for(unsigned i = 0; i < count; ++i) {
        const unsigned entry = order[i], kind = kinds[entry];
        if(kind == FLASH_KIND) {
            memcpy(next, &out->flash_packet, out->flash_span.bytes);
            next += out->flash_span.bytes;
        } else {
            if(kind != previous) {
                const pvr_poly_hdr_t *header = kind == TAIL_KIND ? &out->materials->tail : &out->materials->strip.cells[kind];
                memcpy(next, header, sizeof(*header));
                next += sizeof(*header);
            }
            if(kind == TAIL_KIND)
                dotr_practice_c500_tail_vertices((void *)next, &out->tail.faces[entry - strips], out->x, out->y);
            else
                dotr_practice_c500_strip_vertices((void *)next, &out->strip.quads[entry], out->x, out->y);
            next += lengths[entry] * sizeof(pvr_vertex_t);
        }
        previous = kind;
    }
    out->span->bytes += bytes;
    return 0;
}

int dotr_practice_c500_finish(dotr_practice_c500_t *out, int invocation) {
    if(!out || out != active)
        return -ESTALE;
    active = NULL;
    const int strip = dotr_practice_c500_strip_close(&out->strip, invocation);
    const int tail = dotr_practice_c500_tail_close(&out->tail, invocation);
    const int flash = dotr_practice_c500_flash_finish(&out->flash, invocation);
    if(strip < 0 || tail < 0 || flash < 0)
        return strip < 0 ? strip : (tail < 0 ? tail : flash);
    if(out->error)
        return out->error;
    if(out->span->bytes != out->start)
        return -ESTALE;
    if(!out->count)
        return finish_early(out);
    if(out->strip.count || out->tail.count || out->flash_span.bytes)
        return -ENOTSUP;
    const pvr_poly_hdr_t *headers[] = {&out->materials->bolt, &out->materials->spark};
    uint16_t order[DOTR_C500_PARTICLES];
    uint8_t kinds[DOTR_C500_PARTICLES];
    return dotr_effect_finish_quads(out->span, out->keys, out->kinds, out->count, headers, order, kinds);
}
