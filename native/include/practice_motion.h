#ifndef DOTR_PRACTICE_MOTION_H
#define DOTR_PRACTICE_MOTION_H
#include <dc/pvr_deform.h>
#include <dc/sh4zam.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "dotrdc_math.h"
#include "dotrdc_prefetch.h"

typedef struct {uint16_t vertex,reserved;float weight,x,y,z;} practice_weight_t;
typedef struct {uint32_t first,count;} practice_joint_t;
typedef struct {
    const practice_weight_t *weights;
    const practice_joint_t *joints;
    const shz_mat4x4_t *palettes;
    const point_t *pose_bounds;
    unsigned vertex_count,joint_count,frame_count,last_frame,generation;
    pvr_deform_vertex_t *vertices;
    pvr_deform_bounds_t bounds;
} practice_motion_t;

/* Admission happens at a fenced mesh load. Immutable assets and scratch
 * remain application-owned; no file or allocation work occurs during pose. */
static inline bool practice_motion_open(practice_motion_t *out,const void *data,
                                       size_t bytes,unsigned expected_vertices) {
    if(!out||!data||((uintptr_t)data&31)||bytes<32)return false;
    const uint32_t *h=data;
    if(h[0]!=0x324d4e41||!h[1]||h[1]!=expected_vertices||h[1]>65535||!h[2]||
       !h[3]||h[3]>4096||!h[4]||h[4]>4096||
       h[5]%32||h[6]%32||h[5]<32+h[3]*8||h[5]>bytes||h[6]>bytes||h[6]<h[5]||
       h[2]>(h[6]-h[5])/sizeof(practice_weight_t)||
       h[7]<h[6]||h[7]>bytes||h[7]%32||
       (size_t)h[3]*h[4]!=(h[7]-h[6])/64||(h[7]-h[6])%64||
       bytes-h[7]!=(size_t)h[4]*32)return false;
    practice_motion_t m={.joints=(const practice_joint_t *)(h+8),
        .weights=(const practice_weight_t *)((const uint8_t *)data+h[5]),
        .palettes=(const shz_mat4x4_t *)((const uint8_t *)data+h[6]),
        .pose_bounds=(const point_t *)((const uint8_t *)data+h[7]),
        .vertex_count=h[1],.joint_count=h[3],.frame_count=h[4],.last_frame=~0u};
    float *sums=calloc(m.vertex_count,sizeof(float));if(!sums)return false;
    unsigned cursor=0;bool valid=true;
    for(unsigned j=0;j<m.joint_count&&valid;++j) {
        const practice_joint_t *g=&m.joints[j];
        if(g->first!=cursor||g->count>h[2]-cursor) {valid=false;break;}
        for(unsigned i=0;i<g->count;++i) {
            dotrdc_prefetch(m.weights+g->first,g->count*sizeof(*m.weights),(i+4)*sizeof(*m.weights));
            const practice_weight_t *w=&m.weights[cursor++];
            if(w->vertex>=m.vertex_count||w->reserved||!isfinite(w->weight)||w->weight<0||
               !isfinite(w->x)||!isfinite(w->y)||!isfinite(w->z)) {valid=false;break;}
            sums[w->vertex]+=w->weight;
        }
    }
    valid=valid&&cursor==h[2];
    for(unsigned i=0;i<m.vertex_count&&valid;++i)valid=shz_fabsf(sums[i]-1)<.0001f;
    free(sums);
    const float *matrices=(const float *)m.palettes;
    for(size_t i=0;i<(size_t)m.joint_count*m.frame_count&&valid;++i) {
        const float *p=matrices+16*i;
        for(unsigned k=0;k<16;++k)if(!isfinite(p[k]))valid=false;
        if(p[3]!=0||p[7]!=0||p[11]!=0||p[15]!=1)valid=false;
    }
    for(unsigned i=0;i<m.frame_count&&valid;++i) {
        const point_t *b=m.pose_bounds+2*i;
        for(unsigned k=0;k<3;++k)
            if(!isfinite((&b[0].x)[k])||!isfinite((&b[1].x)[k])||(&b[0].x)[k]>(&b[1].x)[k])valid=false;
        if(b[0].w!=1||b[1].w!=1)valid=false;
    }
    if(!valid)return false;
    m.vertices=calloc(m.vertex_count,sizeof(*m.vertices));if(!m.vertices)return false;
    *out=m;return true;
}
static inline bool practice_motion_pose(practice_motion_t *m,unsigned age) {
    unsigned frame=age%m->frame_count;
    if(frame==m->last_frame)return true;
    memset(m->vertices,0,m->vertex_count*sizeof(*m->vertices));
    shz_mat4x4_t saved;shz_xmtrx_store_4x4(&saved);
    for(unsigned joint=0;joint<m->joint_count;++joint) {
        const shz_mat4x4_t *palette=m->palettes+(size_t)frame*m->joint_count;
        dotrdc_prefetch(palette,m->joint_count*sizeof(*palette),(joint+1)*sizeof(*palette));
        dotrdc_prefetch(palette,m->joint_count*sizeof(*palette),(joint+1)*sizeof(*palette)+32);
        shz_xmtrx_load_4x4(&m->palettes[(size_t)frame*m->joint_count+joint]);
        const practice_joint_t *g=&m->joints[joint];
        for(unsigned i=0;i<g->count;++i) {
            dotrdc_prefetch(m->weights+g->first,g->count*sizeof(*m->weights),(i+4)*sizeof(*m->weights));
            const practice_weight_t *w=&m->weights[g->first+i];
            shz_vec4_t p=shz_xmtrx_transform_vec4(shz_vec4_init(w->x,w->y,w->z,1));
            point_t *v=&m->vertices[w->vertex].position;
            v->x+=p.x*w->weight;v->y+=p.y*w->weight;v->z+=p.z*w->weight;v->w=1;
        }
    }
    shz_xmtrx_load_4x4(&saved);
    /* Immutable palettes/weights and CRC-admitted prepared pose bounds.
     * KOS frustum admission only needs this AABB, not a per-frame sphere. */
    m->bounds.minimum=m->pose_bounds[2*frame];
    m->bounds.maximum=m->pose_bounds[2*frame+1];
    m->last_frame=frame;if(!++m->generation)m->generation=1;return true;
}
#endif
