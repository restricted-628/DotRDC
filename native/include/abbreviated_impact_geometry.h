#ifndef DOTR_ABBREVIATED_IMPACT_GEOMETRY_H
#define DOTR_ABBREVIATED_IMPACT_GEOMETRY_H
#include "abbreviated_battle.h"
#include "abbreviated_assets.h"
/* Caller supplies ABBREVIATED_SINCOS(angle,&sin,&cos). Target uses SH4ZAM;
 * host checks use scalar trigonometry and label that provider explicitly. */
#ifndef ABBREVIATED_SINCOS
#error Define the selected math provider before including this header
#endif

enum {ABBREVIATED_SLASH,ABBREVIATED_SPARKS,ABBREVIATED_RING,
      ABBREVIATED_BURST,ABBREVIATED_RAYS};
enum {ABBREVIATED_LP_TEXTURE,ABBREVIATED_RAY_TEXTURE,ABBREVIATED_RING_TEXTURE,
      ABBREVIATED_BURST_TEXTURE,ABBREVIATED_SPARK_TEXTURE,ABBREVIATED_IMPACT_TEXTURES};
typedef struct {float x,y,z,u,v;} abbreviated_fx_vertex_t;
typedef struct {
    abbreviated_fx_vertex_t vertices[4];
    unsigned kind,texture,alpha;
    uint32_t rgb;
} abbreviated_fx_quad_t;
typedef void (*abbreviated_fx_emit_t)(const abbreviated_fx_quad_t *,void *);
typedef struct {
    float sparks[60][3];
    uint16_t rays[64][3];
    uint32_t seed,phase;
    bool initialized;
} abbreviated_particles_t;
typedef struct {
    abbreviated_impact_t state;
    uint32_t slash_rgb;
    float slash_edge;
    bool active;
} abbreviated_impact_frame_t;

/* Effect-local random stream keeps redraws and gameplay RNG independent.
 * The original game consumes a global RNG; its exact random sequence is
 * not asserted here. Geometry tests feed the same explicit random provider
 * to the original helpers and this native preparation. */
static inline uint32_t abbreviated_random(abbreviated_particles_t *p) {
    p->seed=(p->seed*UINT32_C(1103515245)+12345)&UINT32_C(0x7fffffff);return p->seed;
}
static inline void abbreviated_particles_reset(abbreviated_particles_t *p,uint32_t phase) {
    for(unsigned i=0;i<64;++i)for(unsigned k=0;k<3;++k)p->rays[i][k]=(uint16_t)abbreviated_random(p);
    for(unsigned i=0;i<60;++i) {
        p->sparks[i][0]=(int)(abbreviated_random(p)%100)-50;
        p->sparks[i][2]=abbreviated_random(p)%50;
        p->sparks[i][1]=(int)(abbreviated_random(p)%100)-50;
    }
    p->phase=phase;p->initialized=true;
}
/* Call once per accepted simulation update, before abbreviated_impact_step.
 * The renderer only reads the result, so duplicate/skipped renders cannot
 * accelerate particles, consume random colors or change the effect clock. */
static inline abbreviated_impact_frame_t abbreviated_impact_prepare(
        abbreviated_particles_t *p,const abbreviated_impact_t *s) {
    uint32_t phase=s->flags&UINT32_C(0x80000000);
    if(!p->initialized||p->phase!=phase)abbreviated_particles_reset(p,phase);
    abbreviated_impact_frame_t f={.state=*s,.active=(s->flags&3)==3&&!s->done};
    if(!f.active)return f;
    f.slash_edge=s->slash_edge>=-120?s->slash_edge-80:-200;
    f.slash_rgb=(abbreviated_random(p)%255)<<16;
    f.slash_rgb|=(abbreviated_random(p)%255)<<8;
    f.slash_rgb|=abbreviated_random(p)%255;
    for(unsigned i=0;i<60;++i)for(unsigned k=0;k<3;++k)p->sparks[i][k]*=1.17f;
    return f;
}
typedef struct {float m[3][3];} abbreviated_rotation_t;
static inline abbreviated_rotation_t abbreviated_rotation(const uint16_t angles[3],unsigned phase) {
    float s[3],c[3];
    for(unsigned k=0;k<3;++k)ABBREVIATED_SINCOS((uint16_t)(angles[k]+phase),&s[k],&c[k]);
    /* X, then Y, then Z. Prepare once for all four corners of a ray. */
    return (abbreviated_rotation_t){{
        {c[1]*c[2],s[0]*s[1]*c[2]-c[0]*s[2],c[0]*s[1]*c[2]+s[0]*s[2]},
        {c[1]*s[2],s[0]*s[1]*s[2]+c[0]*c[2],c[0]*s[1]*s[2]-s[0]*c[2]},
        {-s[1],s[0]*c[1],c[0]*c[1]}}};
}
static inline void abbreviated_rotated(abbreviated_fx_vertex_t *out,const float p[3],const abbreviated_rotation_t *r) {
    out->x=r->m[0][0]*p[0]+r->m[0][1]*p[1]+r->m[0][2]*p[2];
    out->y=r->m[1][0]*p[0]+r->m[1][1]*p[1]+r->m[1][2]*p[2];
    out->z=r->m[2][0]*p[0]+r->m[2][1]*p[1]+r->m[2][2]*p[2];
}
static inline void abbreviated_fx_uv(abbreviated_fx_quad_t *q,float w,float h) {
    for(unsigned i=0;i<4;++i){q->vertices[i].u=i&1?w:0;q->vertices[i].v=i&2?h:0;}
}
static inline void abbreviated_impact_geometry(const abbreviated_particles_t *p,
        const abbreviated_impact_frame_t *f,abbreviated_fx_emit_t emit,void *user) {
    if(!f->active)return;
    abbreviated_fx_quad_t q={.kind=ABBREVIATED_SLASH,.texture=ABBREVIATED_RAY_TEXTURE,
        .alpha=f->state.slash_alpha,.rgb=f->slash_rgb};
    if(q.alpha) {
        const uint16_t angles[3]={0,0,(uint16_t)-8192};
        abbreviated_rotation_t r=abbreviated_rotation(angles,0);
        for(unsigned i=0;i<4;++i) {
            float v[3]={abbreviated_slash_shape[i][0],i&2?f->slash_edge:abbreviated_slash_shape[i][1],0};
            abbreviated_rotated(&q.vertices[i],v,&r);
        }
        abbreviated_fx_uv(&q,33,63);emit(&q,user);
    }
    q.kind=ABBREVIATED_SPARKS;q.texture=ABBREVIATED_SPARK_TEXTURE;
    q.alpha=f->state.spark_alpha;q.rgb=0xb05060;
    if(q.alpha)for(unsigned i=0;i<60;++i) {
        for(unsigned k=0;k<4;++k)q.vertices[k]=(abbreviated_fx_vertex_t){
            p->sparks[i][0]+(k&1?2.5f:-2.5f),p->sparks[i][1]+(k&2?-2.5f:2.5f),p->sparks[i][2],0,0};
        abbreviated_fx_uv(&q,31,31);emit(&q,user);
    }
    q.kind=ABBREVIATED_RING;q.texture=ABBREVIATED_RING_TEXTURE;
    for(unsigned ring=0;ring<2;++ring) {
        q.alpha=f->state.ring_alpha[ring];if(!q.alpha)continue;
        for(unsigned segment=0;segment<30;++segment) {
            for(unsigned k=0;k<4;++k) {
                float radius=k&1?(ring?130.0f:115.0f):120.0f;
                unsigned point=segment+(k>>1);
                q.vertices[k]=(abbreviated_fx_vertex_t){radius*abbreviated_circle[point][0],
                    radius*abbreviated_circle[point][1],0,k&2?32:0,k&1?0:64};
            }
            emit(&q,user);
        }
    }
    q.kind=ABBREVIATED_BURST;q.texture=ABBREVIATED_BURST_TEXTURE;q.alpha=f->state.alpha;
    if(q.alpha)for(unsigned corner=0;corner<4;++corner) {
        float x=(corner==1||corner==2)?100:-100,y=corner<2?100:-100;
        q.vertices[0]=(abbreviated_fx_vertex_t){x,y,0,0,0};
        q.vertices[1]=(abbreviated_fx_vertex_t){0,y,0,0,0};
        q.vertices[2]=(abbreviated_fx_vertex_t){x,0,0,0,0};
        q.vertices[3]=(abbreviated_fx_vertex_t){0,0,0,0,0};
        abbreviated_fx_uv(&q,32,32);emit(&q,user);
    }
    q.kind=ABBREVIATED_RAYS;q.texture=ABBREVIATED_RAY_TEXTURE;q.alpha=f->state.ray_alpha;
    if(q.alpha)for(unsigned ray=0;ray<64;++ray) {
        abbreviated_rotation_t r=abbreviated_rotation(p->rays[ray],f->state.rotation);
        for(unsigned k=0;k<4;++k)abbreviated_rotated(&q.vertices[k],abbreviated_ray_shape[k],&r);
        abbreviated_fx_uv(&q,33,63);emit(&q,user);
    }
}
#endif
