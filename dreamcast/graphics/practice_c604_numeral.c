#include "practice_c604_numeral.h"
#include "duel_numeral_ranges.h"

#include <errno.h>
#include <math.h>
#include <string.h>

static dotr_practice_c604_numeral_t *active;

int dotr_practice_c604_numeral_bind(pvr_poly_hdr_t *out, const pvr_txr_surface_t *surface) {
    if(!out || !surface)
        return -EINVAL;
    if(!surface->vram || surface->width != DOTR_DUEL_NUMERAL_WIDTH ||
       surface->height != DOTR_DUEL_NUMERAL_HEIGHT || surface->format != PVR_TXR_SURFACE_PAL4BPP ||
       surface->layout != PVR_TXR_SURFACE_TWIDDLED || surface->mipmapped)
        return -EBADMSG;
    const uint32_t format = pvr_txr_surface_pvr_format(surface);
    if(format == UINT32_MAX)
        return -EBADMSG;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, format | PVR_TXRFMT_4BPP_PAL(DOTR_DUEL_NUMERAL_PALETTE_BANK),
                    DOTR_DUEL_NUMERAL_WIDTH, DOTR_DUEL_NUMERAL_HEIGHT, surface->vram, PVR_FILTER_NONE);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_INVSRCALPHA;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(out, &c);
    return 0;
}

int dotr_practice_c604_numeral_begin(dotr_practice_c604_numeral_t *capture,
                                     const pvr_poly_hdr_t *material, dotr_field_packet_buffer_t *span,
                                     float origin_x, float origin_y) {
    if(!capture || !material || !span || !span->packets || span->bytes > span->capacity ||
       (((uintptr_t)span->packets | span->bytes) & 31u) || !isfinite(origin_x) || !isfinite(origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    *capture = (dotr_practice_c604_numeral_t){
        .material = material, .span = span, .original_bytes = span->bytes,
        .origin_x = origin_x, .origin_y = origin_y,
    };
    active = capture;
    return 0;
}

void dotr_practice_c604_numeral(const dotr_c604_numeral_t *numeral) {
    dotr_practice_c604_numeral_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!numeral || numeral->left >= numeral->right || numeral->top >= numeral->bottom ||
       numeral->row > 192 || numeral->gain > 128 ||
       capture->count == sizeof(capture->digits) / sizeof(capture->digits[0])) {
        capture->error = -ENOTSUP;
        return;
    }
    /* Source alpha test keeps the destination when the whole glyph fades out. */
    if(numeral->gain)
        capture->digits[capture->count++] = *numeral;
}

int dotr_practice_c604_numeral_finish(dotr_practice_c604_numeral_t *capture, int invocation) {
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
    if(!capture->count)
        return 0;
    const size_t need = sizeof(pvr_poly_hdr_t) + capture->count * 4 * sizeof(pvr_vertex_t);
    if(need > span->capacity - span->bytes)
        return -ENOSPC;
    uint8_t *next = (uint8_t *)span->packets + span->bytes;
    memcpy(next, capture->material, sizeof(pvr_poly_hdr_t));
    pvr_vertex_t *vertices = (void *)(next + sizeof(pvr_poly_hdr_t));
    /* The source prepends each digit to OT key zero. PAL4 holds the
     * authored tint and silhouette. Vertex RGB supplies the live gain. */
    for(unsigned i = capture->count; i; --i) {
        const dotr_c604_numeral_t *digit = &capture->digits[i - 1];
        const unsigned gain = (digit->gain * 255 + 64) >> 7;
        for(unsigned j = 0; j < 4; ++j) {
            const bool right = j & 1, bottom = j & 2;
            vertices[j] = (pvr_vertex_t){
                .flags = j == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = (right ? digit->right : digit->left) * 0x1p-4f - capture->origin_x,
                .y = (bottom ? digit->bottom : digit->top) * 0x1p-4f - capture->origin_y,
                .z = 0xffffff * 0x1p-24f,
                .u = (right ? 10 : 0) * (1.0f / DOTR_DUEL_NUMERAL_WIDTH),
                .v = (digit->row + (bottom ? 16 : 0)) * (1.0f / DOTR_DUEL_NUMERAL_HEIGHT),
                .argb = 0xff000000u | gain * 0x010101u,
            };
        }
        vertices += 4;
    }
    span->bytes += need;
    return 0;
}
