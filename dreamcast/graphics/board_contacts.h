#ifndef DOTR_BOARD_CONTACTS_H
#define DOTR_BOARD_CONTACTS_H

#include "practice_projection.h"
#include <errno.h>
#include <string.h>

/* Comparison path: a small planar footprint, not an animated silhouette.
 * Two independent INCLUDE triangles make overlaps a union. Clip in world
 * space just like the raised sides; only publish a complete list. */
static inline int dotr_board_contacts(void *out, size_t capacity, size_t *written,
        const pvr_frustum_t *frustum, const float (*centers)[3], unsigned count,
        const pvr_mod_hdr_t *header) {
    _Static_assert(sizeof(pvr_mod_hdr_t)==32 && sizeof(pvr_modifier_vol_t)==64,
                   "modifier packet layout");
    size_t bytes=0;
    *written=0;
    for(unsigned i=0; i<count; ++i) {
        const float x=centers[i][0], y=centers[i][1]+0.15f, z=centers[i][2];
        const float xz[4][2]={{x-16,z},{x,z-13},{x,z+13},{x+16,z}};
        for(unsigned t=0; t<2; ++t) {
            _Alignas(32) pvr_vertex_t input[3]={0}, clipped[PVR_FRUSTUM_CLIP_MAX_VERTICES];
            for(unsigned j=0; j<3; ++j) {
                unsigned k=t ? 3-j : j;
                input[j].flags=j==2 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
                input[j].x=xz[k][0]; input[j].y=y; input[j].z=xz[k][1];
            }
            pvr_frustum_clip_result_t result;
            if(pvr_frustum_clip_triangle(clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,input,
                                         frustum,0,&result)<0)
                return -errno;
            for(size_t j=0; j<result.output_vertices; j+=3) {
                if(capacity-bytes<96) return -ENOSPC;
                const pvr_vertex_t *v=clipped+j;
                const pvr_modifier_vol_t tri={
                    .flags=PVR_CMD_VERTEX_EOL,
                    .ax=v[0].x,.ay=v[0].y,.az=v[0].z,
                    .bx=v[1].x,.by=v[1].y,.bz=v[1].z,
                    .cx=v[2].x,.cy=v[2].y,.cz=v[2].z,
                };
                uint8_t *packet=(uint8_t *)out+bytes;
                memcpy(packet,header,sizeof(*header));
                memcpy(packet+32,&tri,sizeof(tri));
                bytes+=96;
            }
        }
    }
    *written=bytes;
    return 0;
}
#endif
