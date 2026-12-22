#include "practice_c500_strip.h"

#include <errno.h>
#include <float.h>
#include <math.h>
#include <string.h>

static dotr_practice_c500_strip_t *active;

int dotr_practice_c500_strip_bind(dotr_practice_c500_strip_materials_t *out,
                                 const pvr_txr_surface_t cells[2]) {
    if(!out || !cells)
        return -EINVAL;
    unsigned formats[2];
    for(unsigned i = 0; i < 2; ++i) {
        if(!cells[i].vram || cells[i].width != 32 || cells[i].height != 64 ||
           cells[i].format != PVR_TXR_SURFACE_PAL8BPP ||
           cells[i].layout != PVR_TXR_SURFACE_TWIDDLED || cells[i].mipmapped)
            return -EBADMSG;
        formats[i] = pvr_txr_surface_pvr_format(&cells[i]);
        if(formats[i] == UINT32_MAX)
            return -EBADMSG;
    }
    for(unsigned i = 0; i < 2; ++i) {
        pvr_poly_cxt_t c;
        const unsigned format = formats[i] | PVR_TXRFMT_8BPP_PAL(3);
        pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, format, 32, 64, cells[i].vram, PVR_FILTER_BILINEAR);
        c.gen.culling = PVR_CULLING_NONE;
        c.gen.fog_type = PVR_FOG_DISABLE;
        c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        c.depth.write = PVR_DEPTHWRITE_DISABLE;
        c.blend.src = PVR_BLEND_SRCALPHA;
        c.blend.dst = PVR_BLEND_ONE;
        c.txr.env = PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_poly_compile(&out->cells[i], &c);
    }
    return 0;
}

int dotr_practice_c500_strip_begin(dotr_practice_c500_strip_t *capture,
                                  const dotr_practice_c500_strip_materials_t *materials,
                                  dotr_field_packet_buffer_t *span, float origin_x, float origin_y) {
    if(!capture || !materials || !span || !span->packets || span->bytes > span->capacity ||
       (((uintptr_t)span->packets | span->bytes) & 31u) || !isfinite(origin_x) || !isfinite(origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    *capture = (dotr_practice_c500_strip_t){
        .materials = materials, .span = span, .original_bytes = span->bytes,
        .origin_x = origin_x, .origin_y = origin_y,
    };
    active = capture;
    return 0;
}

void dotr_practice_c500_strip_quad(const dotr_c500_strip_quad_t *quad) {
    dotr_practice_c500_strip_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!quad || quad->cell >= 2 || capture->count >= 2) {
        capture->error = -ENOTSUP;
        return;
    }
    for(unsigned i = 0; i < 4; ++i) {
        const float w = quad->corners[i].raw_w;
        if(!(w >= FLT_MIN) || !isfinite(w)) {
            capture->error = -EBADMSG;
            return;
        }
    }
    capture->quads[capture->count++] = *quad;
}

int dotr_practice_c500_strip_close(dotr_practice_c500_strip_t *capture, int invocation) {
    if(!capture || capture != active)
        return -ESTALE;
    active = NULL;
    return invocation < 0 ? invocation : capture->error;
}

void dotr_practice_c500_strip_vertices(pvr_vertex_t out[4], const dotr_c500_strip_quad_t *quad,
                                        float origin_x, float origin_y) {
    for(unsigned j = 0; j < 4; ++j) {
        const dotr_c500_strip_corner_t *corner = &quad->corners[j];
        out[j] = (pvr_vertex_t){
            .flags = j == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = corner->x * 0x1p-4f - origin_x,
            .y = corner->y * 0x1p-4f - origin_y,
            .z = 1.0f / corner->raw_w,
            .u = (float)(j & 1u), .v = (float)(j >> 1), .argb = 0xffffffff,
        };
    }
}

int dotr_practice_c500_strip_finish(dotr_practice_c500_strip_t *capture, int invocation) {
    const int status = dotr_practice_c500_strip_close(capture, invocation);
    if(status < 0)
        return status;
    dotr_field_packet_buffer_t *span = capture->span;
    if(span->bytes != capture->original_bytes)
        return -ESTALE;

    /* The two source halves prepend to their OT buckets. Traverse the
     * larger key first, with the later half first on a tie. */
    const unsigned first = capture->count == 2 &&
                           capture->quads[1].order >= capture->quads[0].order;
    const bool shared = capture->count == 2 && capture->quads[0].cell == capture->quads[1].cell;
    const size_t need = capture->count * (4 * sizeof(pvr_vertex_t) + sizeof(pvr_poly_hdr_t)) -
                        (shared ? sizeof(pvr_poly_hdr_t) : 0);
    if(need > span->capacity - span->bytes)
        return -ENOSPC;
    uint8_t *next = (uint8_t *)span->packets + span->bytes;
    for(unsigned i = 0; i < capture->count; ++i) {
        const dotr_c500_strip_quad_t *quad = &capture->quads[first ^ i];
        if(!i || !shared) {
            memcpy(next, &capture->materials->cells[quad->cell], sizeof(pvr_poly_hdr_t));
            next += sizeof(pvr_poly_hdr_t);
        }
        dotr_practice_c500_strip_vertices((void *)next, quad, capture->origin_x, capture->origin_y);
        next += 4 * sizeof(pvr_vertex_t);
    }
    span->bytes += need;
    return 0;
}
