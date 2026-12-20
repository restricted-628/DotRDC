#ifndef DOTR_PRACTICE_LIGHTING_H
#define DOTR_PRACTICE_LIGHTING_H
#include "practice_motion.h"
#include <dc/pvr_lighting.h>
#ifdef __DREAMCAST__
#include <arch/timer.h>
static uint64_t practice_normal_profile_us,practice_shade_profile_us;
#endif

enum {PRACTICE_LIGHT_BATCH=128,PRACTICE_LIGHT_WORK_BYTES=8192};
typedef struct {
    pvr_lighting_sample_t samples[PRACTICE_LIGHT_BATCH];
    uint32_t colors[PRACTICE_LIGHT_BATCH];
    pvr_lighting_prepared_t prepared;
    pvr_light_t lights[3];
    pvr_normal_matrix_t normal;
} __attribute__((aligned(32))) practice_light_work_t;
_Static_assert(sizeof(practice_light_work_t)<=PRACTICE_LIGHT_WORK_BYTES,"Lighting cache half overflow");
typedef struct {float ambient[3],diffuse[3];} practice_light_material_t;
typedef struct {
    const practice_light_material_t *materials;
    const practice_joint_t *groups;
    const uint16_t *indices;
    const int16_t (*normals)[4];
    const shz_mat4x4_t *palettes;
    unsigned material_count,last_normal_generation,last_light_generation;
    float last_facing;
    uint32_t *colors;
    bool constant_colors,constant_ready;
} practice_lighting_t;

static inline bool practice_lighting_open(practice_lighting_t *out,const void *data,
    size_t bytes,const practice_motion_t *motion,unsigned animation_crc) {
    if(!out||!data||((uintptr_t)data&31)||bytes<64||!motion||!motion->vertices)return false;
    const uint32_t *h=data;
    unsigned bindings=motion->joints[motion->joint_count-1].first+motion->joints[motion->joint_count-1].count;
    if(h[0]!=0x324c4d4e||h[1]!=motion->vertex_count||h[2]!=bindings||h[3]!=motion->joint_count||
       h[4]!=motion->frame_count||!h[5]||h[5]>h[1]||h[11]!=animation_crc||h[12]||h[13]||h[14]||h[15]||
       h[6]!=64||h[7]!=h[6]+(size_t)h[5]*24||h[8]!=h[7]+(size_t)h[5]*8||
       h[9]<h[8]+(size_t)h[1]*2||h[9]%32||h[10]<h[9]+(size_t)bindings*8||h[10]%32||
       h[10]>bytes||(bytes-h[10])!=(size_t)h[3]*h[4]*64)return false;
    const uint8_t *b=data;
    practice_lighting_t n={.materials=(const void *)(b+h[6]),.groups=(const void *)(b+h[7]),
        .indices=(const void *)(b+h[8]),.normals=(const void *)(b+h[9]),.palettes=(const void *)(b+h[10]),
        .material_count=h[5],.constant_colors=true};
    uint8_t *seen=calloc(h[1],1);if(!seen)return false;
    bool valid=true;unsigned cursor=0;
    for(unsigned i=0;i<n.material_count&&valid;++i) {
        const float *m=(const float *)&n.materials[i];
        for(unsigned j=0;j<6;++j)if(!isfinite(m[j])||m[j]<0)valid=false;
        for(unsigned j=3;j<6;++j)if(m[j]!=0)n.constant_colors=false;
        const practice_joint_t *g=n.groups+i;
        if(g->first!=cursor||g->count>h[1]-cursor){valid=false;break;}
        for(unsigned j=0;j<g->count;++j) {
            unsigned v=n.indices[cursor++];
            if(v>=h[1]||seen[v]){valid=false;break;}seen[v]=1;
        }
    }
    valid=valid&&cursor==h[1];free(seen);
    for(unsigned i=0;i<bindings&&valid;++i)valid=n.normals[i][3]==0;
    for(size_t i=0;i<(size_t)h[3]*h[4]&&valid;++i) {
        const float *p=(const float *)&n.palettes[i];
        for(unsigned k=0;k<16;++k)if(!isfinite(p[k]))valid=false;
        if(p[3]||p[7]||p[11]||p[12]||p[13]||p[14]||p[15]!=1)valid=false;
    }
    if(!valid)return false;
    n.colors=calloc(h[1],sizeof(*n.colors));if(!n.colors)return false;
    *out=n;return true;
}
static inline bool practice_lighting_pose(practice_lighting_t *n,practice_motion_t *m,
    float facing,const float direction[3],practice_light_work_t *w) {
    if(!n||!n->colors||!w||m->last_frame>=m->frame_count||(facing!=1&&facing!=-1))return false;
    unsigned frame=m->last_frame;
    if(n->last_light_generation==m->generation&&n->last_facing==facing)return true;
#ifdef __DREAMCAST__
    uint64_t began=timer_us_gettime64();
#endif
    if(n->last_normal_generation!=m->generation) {
        for(unsigned i=0;i<m->vertex_count;++i)m->vertices[i].normal=(vector_t){0};
        shz_mat4x4_t saved;shz_xmtrx_store_4x4(&saved);
        for(unsigned joint=0;joint<m->joint_count;++joint) {
            shz_xmtrx_load_4x4(&n->palettes[(size_t)frame*m->joint_count+joint]);
            const practice_joint_t *g=m->joints+joint;
            for(unsigned k=0;k<g->count;++k) {
                unsigned at=g->first+k;const practice_weight_t *weight=m->weights+at;
                const int16_t *v=n->normals[at];
                shz_vec4_t r=shz_xmtrx_transform_vec4(shz_vec4_init(v[0]/4096.f,v[1]/4096.f,v[2]/4096.f,0));
                vector_t *dst=&m->vertices[weight->vertex].normal;
                dst->x+=r.x*weight->weight;dst->y+=r.y*weight->weight;dst->z+=r.z*weight->weight;
            }
        }
        shz_xmtrx_load_4x4(&saved);
        for(unsigned i=0;i<m->vertex_count;++i) {
            vector_t *p=&m->vertices[i].normal;
            shz_vec3_t r=shz_vec3_normalize_safe(shz_vec3_init(p->x,p->y,p->z));
            /* KOS deformation normals are directions: w must remain zero,
             * including when the cached/clipped fallback reads this pose. */
            *p=(vector_t){.x=r.x,.y=r.y,.z=r.z};
        }
        n->last_normal_generation=m->generation;
    }
#ifdef __DREAMCAST__
    uint64_t shaded=timer_us_gettime64();practice_normal_profile_us+=shaded-began;
#endif
    for(unsigned material=0;material<n->material_count;++material) {
        const practice_light_material_t *mat=n->materials+material;
        pvr_light_t light={.kind=PVR_LIGHT_DIRECTIONAL,
            .source.direction={.x=direction[0],.y=direction[1],.z=direction[2]},
            .color={.x=mat->diffuse[0],.y=mat->diffuse[1],.z=mat->diffuse[2]},.intensity=1};
        pvr_lighting_context_t context={.ambient={mat->ambient[0],mat->ambient[1],mat->ambient[2]},.lights=&light};
        pvr_lighting_result_t result;
        /* Degenerate blended normals receive ambient only, never a fabricated direction. */
        w->samples[0]=(pvr_lighting_sample_t){.normal={.y=1},.color={1,1,1,1}};
        pvr_lighting_stream_t stream={.samples=w->samples,.sample_count=1,.stride=sizeof(w->samples[0])};
        if(pvr_lighting_prepare(&w->prepared,w->lights,3,&context)||
           pvr_lighting_apply_prepared(w->colors,1,&stream,&w->prepared,&result))return false;
        uint32_t ambient=w->colors[0];context.light_count=1;
        if(pvr_lighting_prepare(&w->prepared,w->lights,3,&context))return false;
        const practice_joint_t *g=n->groups+material;
        for(unsigned first=0;first<g->count;first+=PRACTICE_LIGHT_BATCH) {
            unsigned count=g->count-first;if(count>PRACTICE_LIGHT_BATCH)count=PRACTICE_LIGHT_BATCH;
            for(unsigned k=0;k<count;++k) {
                const pvr_deform_vertex_t *v=m->vertices+n->indices[g->first+first+k];
                bool nonzero=v->normal.x||v->normal.y||v->normal.z;
                w->samples[k]=(pvr_lighting_sample_t){.position=v->position,
                    .normal=nonzero?(vector_t){.x=v->normal.x*facing,.y=v->normal.y,.z=v->normal.z*facing}:(vector_t){.y=1},
                    .color={1,1,1,1}};
            }
            stream.sample_count=count;
            if(pvr_lighting_apply_prepared(w->colors,count,&stream,&w->prepared,&result))return false;
            for(unsigned k=0;k<count;++k) {
                unsigned v=n->indices[g->first+first+k];const vector_t *normal=&m->vertices[v].normal;
                n->colors[v]=(normal->x||normal->y||normal->z)?w->colors[k]:ambient;
            }
        }
    }
#ifdef __DREAMCAST__
    practice_shade_profile_us+=timer_us_gettime64()-shaded;
#endif
    n->last_light_generation=m->generation;n->last_facing=facing;return true;
}

/* Render colors do not require deformed normals when every immutable
 * material has zero diffuse contribution. Keep the general normal-producing
 * function above for consumers that explicitly need those normals. */
static inline bool practice_lighting_render(practice_lighting_t *n,practice_motion_t *m,
    float facing,const float direction[3],practice_light_work_t *w) {
    if(!n||!m||!n->colors||!w||m->last_frame>=m->frame_count||(facing!=1&&facing!=-1))return false;
    if(!n->constant_colors)return practice_lighting_pose(n,m,facing,direction,w);
    if(n->constant_ready)return true;
    for(unsigned material=0;material<n->material_count;++material) {
        const practice_light_material_t *mat=n->materials+material;
        pvr_lighting_context_t context={.ambient={mat->ambient[0],mat->ambient[1],mat->ambient[2]}};
        pvr_lighting_result_t result;
        w->samples[0]=(pvr_lighting_sample_t){.normal={.y=1},.color={1,1,1,1}};
        pvr_lighting_stream_t stream={.samples=w->samples,.sample_count=1,.stride=sizeof(w->samples[0])};
        if(pvr_lighting_prepare(&w->prepared,w->lights,3,&context)||
           pvr_lighting_apply_prepared(w->colors,1,&stream,&w->prepared,&result))return false;
        const practice_joint_t *g=n->groups+material;
        for(unsigned k=0;k<g->count;++k)n->colors[n->indices[g->first+k]]=w->colors[0];
    }
    n->constant_ready=true;
    return true;
}
#endif
