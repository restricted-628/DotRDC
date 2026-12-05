#include "practice_c605_flakes.h"
#include "dreamcast/c605_flake.h"

#include <errno.h>
#include <math.h>
#include <string.h>

static dotr_practice_c605_flakes_t *active;

int dotr_practice_c605_flakes_bind(dotr_practice_c605_materials_t *out,
                                   const pvr_txr_surface_t *defeat) {
    if(!out || !defeat)
        return -EINVAL;
    if(!defeat->vram || defeat->width != 128 || defeat->height != 64 ||
       defeat->format != PVR_TXR_SURFACE_ARGB1555 || defeat->layout != PVR_TXR_SURFACE_TWIDDLED ||
       defeat->mipmapped || defeat->byte_size != 16384 || defeat->capacity < defeat->byte_size)
        return -EBADMSG;
    const uint32_t format = pvr_txr_surface_pvr_format(defeat);
    if(format == UINT32_MAX)
        return -EBADMSG;
    for(unsigned i = 0; i < 8; ++i) {
        /* Morton order stores each aligned 32x32 region contiguously. */
        const unsigned offset = ((i & 3u) * 2 + (i >> 2)) * 2048;
        pvr_sprite_cxt_t c;
        pvr_sprite_cxt_txr(&c, PVR_LIST_TR_POLY, format, 32, 32,
                          (uint8_t *)defeat->vram + offset, PVR_FILTER_BILINEAR);
        c.gen.culling = PVR_CULLING_NONE;
        c.gen.fog_type = PVR_FOG_DISABLE;
        c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
        c.depth.write = PVR_DEPTHWRITE_DISABLE;
        c.blend.src = PVR_BLEND_SRCALPHA;
        c.blend.dst = PVR_BLEND_ONE;
        c.txr.env = PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_sprite_compile(&out->cells[i], &c);
    }
    return 0;
}

int dotr_practice_c605_flakes_begin(dotr_practice_c605_flakes_t *capture,
                                    const dotr_practice_c605_materials_t *materials,
                                    dotr_field_packet_buffer_t *span, float origin_x, float origin_y) {
    if(!capture || !materials || !span || !span->packets || span->bytes > span->capacity ||
       (((uintptr_t)span->packets | span->bytes) & 31u) || !isfinite(origin_x) || !isfinite(origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    const size_t end_offset = span->capacity & ~(size_t)31;
    uint8_t *end = (uint8_t *)span->packets + end_offset;
    *capture = (dotr_practice_c605_flakes_t){
        .materials = materials, .span = span, .next = end, .end = end,
        .remaining = end_offset - span->bytes, .original_bytes = span->bytes,
        .origin_x = origin_x, .origin_y = origin_y,
    };
    active = capture;
    return 0;
}

static void prepend_header(dotr_practice_c605_flakes_t *capture) {
    const unsigned alpha = (capture->gain * 255 + 64) >> 7;
    capture->next -= sizeof(pvr_sprite_hdr_t);
    pvr_sprite_hdr_t *header = (void *)capture->next;
    *header = capture->materials->cells[capture->cell];
    header->argb = alpha << 24 | 0xffffff;
    capture->remaining -= sizeof(*header);
}

void dotr_practice_c605_flake(const dotr_c605_flake_t *flake) {
    dotr_practice_c605_flakes_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!flake || flake->cell >= 8 || flake->gain > 128 || capture->count == 512) {
        capture->error = -ENOTSUP;
        return;
    }
    if(!flake->gain || flake->left == flake->right || flake->top == flake->bottom)
        return;
    if(flake->left > flake->right || flake->top > flake->bottom) {
        capture->error = -ENOTSUP;
        return;
    }

    /* Source primitives prepend to the zero OT key. Build backward to
     * retain order, sharing state only across adjacent equal sprites. */
    const bool change = capture->count && (capture->cell != flake->cell || capture->gain != flake->gain);
    if(capture->remaining < sizeof(pvr_sprite_txr_t) + (1 + change) * sizeof(pvr_sprite_hdr_t)) {
        capture->error = -ENOSPC;
        return;
    }
    if(change)
        prepend_header(capture);
    capture->cell = flake->cell;
    capture->gain = flake->gain;
    capture->next -= sizeof(pvr_sprite_txr_t);
    capture->remaining -= sizeof(pvr_sprite_txr_t);
    ++capture->count;
    const float left = flake->left * 0x1p-4f - capture->origin_x;
    const float right = flake->right * 0x1p-4f - capture->origin_x;
    const float top = flake->top * 0x1p-4f - capture->origin_y;
    const float bottom = flake->bottom * 0x1p-4f - capture->origin_y;
    const float depth = 0xffffff * 0x1p-24f;
    pvr_sprite_txr_t *sprite = (void *)capture->next;
    *sprite = (pvr_sprite_txr_t){
        .flags = PVR_CMD_VERTEX_EOL,
        .ax = left, .ay = bottom, .az = depth,
        .bx = left, .by = top, .bz = depth,
        .cx = right, .cy = top, .cz = depth,
        .dx = right, .dy = bottom,
        .auv = PVR_PACK_16BIT_UV(0.0f, 1.0f), .buv = PVR_PACK_16BIT_UV(0.0f, 0.0f),
        .cuv = PVR_PACK_16BIT_UV(1.0f, 0.0f),
    };
}

int dotr_practice_c605_flakes_finish(dotr_practice_c605_flakes_t *capture, int invocation) {
    if(!capture || capture != active)
        return -ESTALE;
    active = NULL;
    if(invocation < 0)
        return invocation;
    if(capture->error)
        return capture->error;
    dotr_field_packet_buffer_t *span = capture->span;
    if(span->bytes != capture->original_bytes)
        return -ESTALE;
    if(capture->count) {
        prepend_header(capture);
        const size_t bytes = capture->end - capture->next;
        memmove((uint8_t *)span->packets + span->bytes, capture->next, bytes);
        span->bytes += bytes;
    }
    return 0;
}
