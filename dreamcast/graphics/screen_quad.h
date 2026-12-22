#ifndef DOTR_SCREEN_QUAD_H
#define DOTR_SCREEN_QUAD_H

#include <dc/pvr.h>
#include <sh4der_kos_screen.h>

/* Source viewport is centered in 480 lines. The two textured headers use
 * the active portion of the scanout surface. The color header ignores UV. */
static inline int dotr_submit_screen_quad_region(const pvr_poly_hdr_t *header, uint32_t argb,
                                                 float u0, float v0, float u1, float v1) {
    _Alignas(32) pvr_vertex_t v[4];
    for(unsigned i=0;i<4;i++) v[i]=(pvr_vertex_t){
        .flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
        .x=i&1?640:0,.y=i&2?464:16,.z=1,
        .u=i&1?u1:u0,.v=i&2?v1:v0,.argb=argb };
    if(pvr_prim(header,sizeof(*header)) < 0)
        return -1;
    return pvr_prim(v,sizeof(v));
}

static inline int dotr_submit_screen_quad_uv(const pvr_poly_hdr_t *header, uint32_t argb,
                                             float u, float v) {
    return dotr_submit_screen_quad_region(header,argb,0,0,u,v);
}

/* Untextured fades share the viewport but not the depth policy. Cache a
 * complete SH4DER packet per room. Only the tint changes between submits;
 * pvr_prim consumes the CPU bytes before the next layer can reuse them. */
typedef sh4der_kos_screen_packet_t dotr_screen_fade_t;
_Static_assert(sizeof(dotr_screen_fade_t)==5*32, "one header and four vertices");

static inline void dotr_prepare_screen_fade(dotr_screen_fade_t *fade, pvr_poly_cxt_t *c) {
    pvr_poly_compile(&fade->header, c);
    for(unsigned i=0;i<4;++i)
        fade->vertices[i]=(pvr_vertex_t){
            .flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x=i&1 ? 640 : 0, .y=i&2 ? 464 : 16, .z=1,
            .u=i&1 ? 640.f/1024 : 0, .v=i&2 ? 448.f/512 : 0 };
}

static inline int dotr_submit_screen_quad(dotr_screen_fade_t *fade, uint32_t argb) {
    for(unsigned i=0;i<4;++i) fade->vertices[i].argb=argb;
    return pvr_prim(fade,sizeof(*fade));
}
#endif
