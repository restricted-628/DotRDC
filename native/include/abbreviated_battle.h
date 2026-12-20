#ifndef DOTR_ABBREVIATED_BATTLE_H
#define DOTR_ABBREVIATED_BATTLE_H
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

/* Native presentation clocks for the admitted C604/C605 paths. No graphics,
 * sound, allocation or rule mutation occurs here. One step means one accepted
 * effect update, not one call to the renderer. Retail-entry byte traces are
 * the independent lifecycle oracle in tests/abbreviated_battle_oracle.py.
 * Integration remains gated on the complete native battle renderer. */
typedef struct {
    unsigned mode,tick,remaining[2];
    uint32_t flags;
    float scale;
    unsigned alpha,counter_alpha;
    unsigned slash_alpha,spark_alpha,ray_alpha,ring_alpha[2],rotation;
    float slash_edge;
    bool target,done;
} abbreviated_impact_t;

typedef struct {
    unsigned mode,tick,remaining[2];
    uint32_t flags;
    float height[2];
    int hold[2];
    bool target,done;
} abbreviated_return_t;

static inline unsigned abbreviated_mode(unsigned attack,unsigned defend,bool defense,bool leader,unsigned damage) {
    bool rebound=!leader&&(attack<defend||(!defense&&attack==defend));
    return damage?(rebound?1:0):(rebound?2:3);
}

static inline void abbreviated_impact_reset_fx(abbreviated_impact_t *s) {
    s->scale=.1f;s->alpha=96;s->counter_alpha=128;
    s->slash_alpha=s->spark_alpha=128;s->ray_alpha=s->ring_alpha[0]=32;
    s->ring_alpha[1]=48;s->slash_edge=180;s->rotation=0;
}
static inline abbreviated_impact_t abbreviated_impact_begin(unsigned mode,bool target,bool fast) {
    assert(mode<4);
    abbreviated_impact_t s={.mode=mode,.remaining={fast?1:20,target?(fast?1:20):0},.target=target};
    abbreviated_impact_reset_fx(&s);return s;
}
static inline unsigned abbreviated_impact_step(abbreviated_impact_t *s) {
    if(s->done)return 8;
    unsigned status=0;
    if(!s->target)s->flags|=2;
    if((s->flags&3)==3) {
        /* The source slash helper advances the edge while drawing, before
         * the main entry updates its fade. Native rendering must consume
         * this edge with the pre-update alpha, without ticking it again. */
        s->slash_edge=s->slash_edge>=-120?s->slash_edge-80:-200;
        if(s->scale<1) {
            /* LkIncrVec uses <= target-step. Reaching the target through an
             * addition is not itself the helper's completion event. */
            if(s->scale<=1.0f-.2f)s->scale+=.2f;
            else {s->scale=1;status=2;}
        } else {
            s->scale+=.005f;
            s->counter_alpha=s->counter_alpha>=8?s->counter_alpha-8:0;
            if(s->slash_edge==-200)s->slash_alpha=s->slash_alpha>=16?s->slash_alpha-16:0;
            s->spark_alpha=s->spark_alpha>=4?s->spark_alpha-4:0;
            s->ray_alpha=s->ray_alpha>=4?s->ray_alpha-4:0;
            for(unsigned i=0;i<2;++i)s->ring_alpha[i]=s->ring_alpha[i]>=4?s->ring_alpha[i]-4:0;
            /* LkDecrBYTE returns success while subtracting to zero, then
             * completion on the following call. Keep that extra update. */
            if(s->alpha>=6)s->alpha-=6;
            else if(s->mode==0||s->mode==3)status=8;
            else if(!(s->flags&UINT32_C(0x80000000))) {
                s->flags|=UINT32_C(0x80000000);
                abbreviated_impact_reset_fx(s);
            }
        }
        s->rotation+=128;
    } else {
        for(unsigned i=0;i<(s->target?2u:1u);++i)if(!(s->flags&(1u<<i))) {
            assert(s->remaining[i]);
            if(!--s->remaining[i])s->flags|=1u<<i;
        }
    }
    if(++s->tick==20)status=2;
    if(s->tick==60)status=8;
    s->done=status==8;return status;
}

/* Read before the accepted update. The mode selects which card loses LP;
 * rebound first hits the target, then returns the effect to the attacker.
 * No-damage modes have no counter, including a zero-valued '+0' glyph. */
static inline bool abbreviated_counter_visible(const abbreviated_impact_t *s) {
    return (s->flags&3)==3&&(s->mode==0||
        (s->mode==1&&(s->flags&UINT32_C(0x80000000))));
}
static inline int abbreviated_impact_center(const abbreviated_impact_t *s) {
    return s->flags&UINT32_C(0x80000000)?170:470;
}
static inline int abbreviated_counter_center(const abbreviated_impact_t *s) {
    return s->mode?170:470;
}

static inline abbreviated_return_t abbreviated_return_begin(unsigned mode,bool target) {
    assert(mode<4);
    return (abbreviated_return_t){.mode=mode,.remaining={20,target?20:0},
        .height={368,368},.hold={23,23},.target=target};
}
static inline unsigned abbreviated_return_step(abbreviated_return_t *s) {
    if(s->done)return 8;
    if(!s->mode)s->flags|=UINT32_C(0xc0000000);
    if(!s->target&&(s->mode==1||s->mode==3)&&s->tick>=21)s->flags|=UINT32_C(0x40000000);
    /* Source processes target destruction before from destruction. Bit 0
     * selects target, bit 1 selects from. Return waits for the other card. */
    for(int i=1;i>=0;--i)if((i==0||s->target)&&(s->mode&(i?1u:2u))) {
        s->height[i]=s->height[i]>=18.4f?s->height[i]-18.4f:0;
        uint32_t release=UINT32_C(0x80000000)>>i;
        if(!(s->flags&release)&&--s->hold[i]<0)s->flags|=release;
    }
    for(int i=1;i>=0;--i)if((i==0||s->target)&&!(s->mode&(i?1u:2u))) {
        uint32_t release=UINT32_C(0x40000000)<<i;
        if((s->flags&release)&&!(s->flags&(1u<<i))) {
            assert(s->remaining[i]);
            if(!--s->remaining[i])s->flags|=1u<<i;
        }
    }
    ++s->tick;s->done=s->tick>=(s->mode?50u:36u);
    return s->done?8:0;
}
#endif
