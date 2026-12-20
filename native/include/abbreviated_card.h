#ifndef DOTR_ABBREVIATED_CARD_H
#define DOTR_ABBREVIATED_CARD_H
#include <assert.h>
#include <stdint.h>

/* Compact native pose, deliberately independent of the PS2 request layout.
 * C604 arrival and C605 return use the same remaining-update interpolation.
 * Angles are signed source turn units, not shortest-arc interpolation. */
typedef struct {
    float position[3],scale[2];
    int32_t rotation[3],look[3];
} abbreviated_card_pose_t;

static inline unsigned abbreviated_card_step(abbreviated_card_pose_t *pose,
        const abbreviated_card_pose_t *target,unsigned remaining) {
    /* Native retirement is idempotent. Retail callers stop invoking their
     * helper at zero; the helper itself would decrement below zero. */
    if(!remaining)return 0;
    float step=1.0f/remaining;
    for(unsigned i=0;i<2;++i)
        pose->scale[i]+=(target->scale[i]-pose->scale[i])*step;
    for(unsigned i=0;i<3;++i) {
        /* Admitted board/card rotations are bounded well inside int32.
         * Truncate each incremental delta before adding, as retail does. */
        assert(pose->rotation[i]>=-131072&&pose->rotation[i]<=131072);
        assert(target->rotation[i]>=-131072&&target->rotation[i]<=131072);
        assert(pose->look[i]>=-131072&&pose->look[i]<=131072);
        assert(target->look[i]>=-131072&&target->look[i]<=131072);
        pose->rotation[i]+=(int32_t)((target->rotation[i]-pose->rotation[i])*step);
        pose->look[i]+=(int32_t)((target->look[i]-pose->look[i])*step);
        pose->position[i]+=(target->position[i]-pose->position[i])*step;
    }
    return remaining-1;
}

/* C605 keeps the top of the large card while its lower edge rises. Clip
 * composed card layers to the same retained fraction; no render-to-texture
 * copy of the card is required. Coordinates here are unprojected card units.
 * Source texture-row rounding belongs to the original RTT path; native
 * composed layers instead preserve their own continuous UV mapping. */
typedef struct {float x,y,w,h,u0,v0,u1,v1;} abbreviated_card_quad_t;
static inline int abbreviated_card_clip(abbreviated_card_quad_t *q,float height) {
    assert(height>=0&&height<=368);
    if(q->w<=0||q->h<=0||height<=0||q->y>=height||q->y+q->h<=0)return 0;
    float top=q->y<0?0:q->y,bottom=q->y+q->h;
    if(bottom>height)bottom=height;
    float delta=q->v1-q->v0,origin=q->v0;
    q->v0=origin+(top-q->y)/q->h*delta;
    q->v1=origin+(bottom-q->y)/q->h*delta;
    q->y=top;q->h=bottom-top;return 1;
}
#endif
