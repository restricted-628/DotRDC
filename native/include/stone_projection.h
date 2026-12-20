#ifndef DOTR_STONE_PROJECTION_H
#define DOTR_STONE_PROJECTION_H
#include <stddef.h>
#include <stdint.h>
#include "dotrdc_prefetch.h"
#include <sh4zam/shz_sh4zam.h>
/* Ordinary RAM, rebuilt sequentially for the current camera. Exact vertex
 * indexing shares work without per-corner cache probes or stale generations. */
typedef struct {float x,y,q;uint32_t tag;} stone_projection_t;
_Static_assert(sizeof(stone_projection_t)==16,"Stone projection footprint");
static inline void stone_projection_prepare(stone_projection_t *cache,
    const void *vertices,unsigned count,size_t stride) {
    const unsigned char *source=vertices;
    for(unsigned i=0;i<count;++i,source+=stride) {
        dotrdc_prefetch(vertices,(size_t)count*stride,(size_t)(i+2)*stride);
        const float *position=(const void *)source;
        shz_vec4_t v=shz_xmtrx_transform_vec4(shz_vec4_init(position[0],position[1],position[2],1));
        float px=800*v.x,py=752*v.y;
        unsigned outside=(v.z<1?1:0)|(px < -320*v.z?2:0)|(px>320*v.z?4:0)|(py < -224*v.z?8:0)|(py>224*v.z?16:0);
        float q=v.z>=1?1.0f/v.z:0;
        cache[i]=(stone_projection_t){320+800*v.x*q,(224-800*0.94f*v.y*q)*(480.0f/448),q,outside};
    }
}
#endif
