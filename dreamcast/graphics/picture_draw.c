#include "picture_draw.h"
#include <errno.h>
#include <string.h>

typedef struct {
    unsigned split;
    float start, middle, edge;
} picture_span_t;

static const picture_span_t spans[] = {
#include "picture_spans.inc"
};

static int emit_picture(const dotr_picture_frame_t *frame, dotr_picture_binding_t binding,
                        const dotr_native_picture_t *picture, bool depth_write,
                        uint8_t *packets, size_t capacity, size_t *used) {
    if(!picture || picture->extent > 128 || picture->depth > 0xffffff ||
       (!picture->reveal && picture->extent != 128 && picture->extent != 0)) {
        errno = EINVAL;
        return -1;
    }
    if(!picture->extent) return 0;
    if(binding.row != picture->row) {
        errno = ESTALE;
        return -1;
    }
    const pvr_txr_surface_t *surface = packets ? dotr_picture_prepared(frame,binding)
                                              : dotr_picture_surface(frame,binding);
    if(!surface) return -1;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(surface),
                     256, 256, surface->vram, PVR_FILTER_NONE);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.txr.env = PVR_TXRENV_REPLACE;
    context.blend.src = PVR_BLEND_ONE;
    context.blend.dst = PVR_BLEND_ZERO;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = depth_write ? PVR_DEPTHWRITE_ENABLE : PVR_DEPTHWRITE_DISABLE;

    /* The compiler need not write the unused header words. Retained
     * packets must not depend on what was on the preparation stack. */
    _Alignas(32) pvr_poly_hdr_t immediate;
    pvr_poly_hdr_t *header = &immediate;
    const picture_span_t *span = &spans[picture->extent];
    float pos[3] = {0, (int)span->split, (int)picture->extent};
    unsigned intervals = span->split == picture->extent ? 1 : 2;
    if(packets) {
        size_t bytes=sizeof(*header)+intervals*intervals*4*sizeof(pvr_vertex_t);
        if(bytes>capacity-*used) { errno=ENOSPC; return -1; }
        header = (void *)(packets + *used);
        *used += sizeof(*header);
    }
    memset(header, 0, sizeof(*header));
    pvr_poly_compile(header, &context);
    if(!packets && pvr_prim(header,sizeof(*header))<0) return -1;
    const float uv0[2] = {span->start, span->edge};
    const float uv1[2] = {span->middle, span->edge};
    const float z = (int)(picture->depth + 1u) * 0x1p-24f;
    for(unsigned y = 0; y < intervals; ++y) {
        for(unsigned x = 0; x < intervals; ++x) {
            _Alignas(32) pvr_vertex_t local[4];
            pvr_vertex_t *corners = packets ? (void *)(packets + *used) : local;
            for(unsigned n = 0; n < 4; ++n) {
                corners[n] = (pvr_vertex_t) {
                    .flags = n == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                    .x = picture->left + pos[x + (n & 1)],
                    .y = picture->top + 16 + pos[y + (n >> 1)],
                    .z = z, .u = n & 1 ? uv1[x] : uv0[x],
                    .v = n & 2 ? uv1[y] : uv0[y], .argb = 0xffffffff
                };
            }
            if(packets) {
                *used+=sizeof(local);
            } else if(pvr_prim(corners,sizeof(local))<0) return -1;
        }
    }
    return 0;
}

int dotr_picture_draw(const dotr_picture_frame_t *frame,dotr_picture_binding_t binding,
                      const dotr_native_picture_t *picture,bool depth_write) {
    return emit_picture(frame,binding,picture,depth_write,NULL,0,NULL);
}

int dotr_picture_append(const dotr_picture_frame_t *frame,dotr_picture_binding_t binding,
                        const dotr_native_picture_t *picture,void *packets,size_t capacity,size_t *used) {
    if(!packets || !used || *used>capacity || (((uintptr_t)packets|*used)&31)) return -EINVAL;
    return emit_picture(frame,binding,picture,false,packets,capacity,used)<0 ? -errno : 0;
}
