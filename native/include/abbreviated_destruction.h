#ifndef DOTR_ABBREVIATED_DESTRUCTION_H
#define DOTR_ABBREVIATED_DESTRUCTION_H
#include "abbreviated_battle.h"
#include "abbreviated_assets.h"
#include <string.h>
/* C605 admitted card destruction. Simulation snapshots are prepared once
 * per accepted update; rendering is read-only. Randomness is local to this
 * presentation, not the original game's global random stream. */
typedef struct {float x,y;uint16_t frame,timer;} abbreviated_flame_t;
typedef struct {float x,y;uint8_t alpha,frame;int16_t tick;} abbreviated_flake_t;
typedef struct {
    abbreviated_flame_t flames[16];
    abbreviated_flake_t flakes[256];
    float cy;
    unsigned alpha,small_alpha;
} abbreviated_destruction_side_t;
typedef struct {
    abbreviated_destruction_side_t sides[2];
    uint32_t seed;
} abbreviated_destruction_t;
typedef struct {
    abbreviated_destruction_side_t sides[2];
    unsigned mask;
} abbreviated_destruction_frame_t;
static inline uint32_t abbreviated_destruction_random(abbreviated_destruction_t *p) {
    p->seed=(p->seed*UINT32_C(1103515245)+12345)&UINT32_C(0x7fffffff);return p->seed;
}
static inline void abbreviated_flake_spawn(abbreviated_destruction_t *p,
        abbreviated_flake_t *f,float height) {
    f->x=.1f*((int)(abbreviated_destruction_random(p)%2560)-1280);
    f->y=(184-height)+.1f*(abbreviated_destruction_random(p)%920);
    f->alpha=128;f->frame=0;f->tick=0;
}
static inline void abbreviated_destruction_begin(abbreviated_destruction_t *p,uint32_t seed) {
    memset(p,0,sizeof(*p));p->seed=seed;
    for(unsigned k=0;k<2;++k){p->sides[k].cy=-150;p->sides[k].alpha=64;p->sides[k].small_alpha=128;}
    for(unsigned i=0;i<16;++i) {
        float x=-160+20*(int)i,y=-150+(int)(abbreviated_destruction_random(p)%32)-16;
        for(unsigned k=0;k<2;++k)p->sides[k].flames[i]=(abbreviated_flame_t){
            .x=x,.y=y,.frame=abbreviated_destruction_random(p)%10};
    }
    for(unsigned k=0;k<2;++k)for(unsigned i=0;i<256;++i) {
        abbreviated_flake_t *f=&p->sides[k].flakes[i];
        abbreviated_flake_spawn(p,f,368);f->tick=-(int)(abbreviated_destruction_random(p)%12);
    }
}
static inline void abbreviated_destruction_prepare(abbreviated_destruction_t *p,
        const abbreviated_return_t *s,abbreviated_destruction_frame_t *f) {
    f->mask=s->done?0:((s->mode&2?1u:0u)|(s->mode&1?2u:0u));
    /* The original still runs target emitters for an absent target in these
     * modes; caller/card handling owns whether that case can be selected. */
    for(unsigned k=0;k<2;++k)if(f->mask&(1u<<k)) {
        abbreviated_destruction_side_t *side=&p->sides[k];
        float velocity=side->cy<202?16:0;
        if(!velocity)side->alpha=side->alpha>=8?side->alpha-8:0;
        for(unsigned i=0;i<16;++i)side->flames[i].y+=velocity;
        side->cy+=velocity;f->sides[k]=*side;
        /* UV is chosen before timer advances. The large flame rate of1
         * advances only when timer>1, so a frame lasts two updates. */
        for(unsigned i=0;i<16;++i) {
            abbreviated_flame_t *a=&side->flames[i];
            if(++a->timer>1){a->timer=0;if(++a->frame>9)a->frame-=10;}
        }
        for(unsigned i=0;i<256;++i) {
            abbreviated_flake_t *a=&side->flakes[i];
            if(++a->tick%8==0){if(++a->frame==8)a->frame=0;}
            /* Respawn occurs exactly as a delayed particle reaches zero;
             * source also moves/fades particles whose delay is negative. */
            if(a->tick) {a->y-=4+i%3;a->alpha=a->alpha>=8?a->alpha-8:0;}
            else abbreviated_flake_spawn(p,a,s->height[k]);
        }
        if(s->height[k]==0)side->small_alpha=side->small_alpha>=32?side->small_alpha-32:0;
    }
}
typedef struct {
    float xy[4][2];
    unsigned kind,side,frame,alpha;
} abbreviated_destruction_quad_t;
typedef void (*abbreviated_destruction_emit_t)(const abbreviated_destruction_quad_t *,void *);
static inline void abbreviated_destruction_geometry(const abbreviated_destruction_frame_t *f,
        abbreviated_destruction_emit_t emit,void *user) {
    for(unsigned k=0;k<2;++k)if(f->mask&(1u<<k)) {
        const abbreviated_destruction_side_t *s=&f->sides[k];
        abbreviated_destruction_quad_t q={.side=k,.alpha=s->alpha};
        if(s->alpha)for(unsigned i=0;i<16;++i) {
            const abbreviated_flame_t *a=&s->flames[i];q.frame=a->frame;
            for(unsigned v=0;v<4;++v){q.xy[v][0]=a->x+abbreviated_flame_corners[v][0];q.xy[v][1]=a->y+abbreviated_flame_corners[v][1];}
            emit(&q,user);
        }
        q.kind=1;
        if(s->small_alpha)for(unsigned i=0;i<256;++i) {
            const abbreviated_flake_t *a=&s->flakes[i];
            if(a->tick<0||!a->alpha)continue;
            q.frame=a->frame;q.alpha=a->alpha<s->small_alpha?a->alpha:s->small_alpha;
            /* Billboard extents depend on projected depth; the renderer
             * expands this centre after projection, without vertical aspect
             * being applied twice. */
            for(unsigned v=0;v<4;++v){q.xy[v][0]=a->x;q.xy[v][1]=a->y;}
            emit(&q,user);
        }
    }
}
#endif
