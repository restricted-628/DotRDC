/* Run the selected entry roots to termination under the SH simulator.
 * Fixed origin/model refs and deterministic RNG; no disc or device calls. */
#include <stdint.h>
#include <string.h>
#include "dreamcast/battle_jitter.h"

static uint32_t work[0x10000/4], seed;
volatile unsigned failures;
static unsigned particles;
static unsigned patterns;
uint32_t D_01E01E00_b350, D_01E01E08_b350;
/* Unused B350 callbacks must stay dormant in its actual entry script. */
void SzEffect_ReqMotionBlur(void) { ++failures; }
void SzEffect_SetBlackOutForBattle(void) { ++failures; }
void SzEffect_SetPointLightForMonster(void) { ++failures; }
int func_001A22C0(float x) { return (int)x; }
static float camera[4];
void func_00195108(void *p,int n) { memset(p,0,n); }
int func_0019A5C8(void) { seed=seed*1664525u+1013904223u; return seed>>17; }
int OBJ_RGB_IN(int8_t *p,int8_t r,int8_t g,int8_t b) { p[0]=r;p[1]=g;p[2]=b;return 0; }
void dotr_init_sine_storage(void *s) { memset(s,0,364); }
float SIN_COS_INRAD(int table,int angle,int cosine) { (void)table;(void)angle;return cosine?1:0; }
int SzEffect_GetFrom(void) { return 0; }
int SzEffect_GetTarget(void) { return 1; }
void PV_IN_(void *dst,const void *src,int second) {
    for (int i=0;i<4;++i) {
        float value;
        memcpy(&value,(const uint8_t *)src+i*4,4);
        int16_t lane=(int16_t)value;
        memcpy((uint8_t *)dst+second*8+i*2,&lane,2);
    }
}
int SzEffect_GetModelRot2(int id,void *p) { (void)id;memset(p,0,12);return 0; }
int SzEffect_GetModelPos2(int id,void *p) { (void)id;memset(p,0,12);return 0; }
int SzEffect_SetRefID2(int unit,int ref,int id) { (void)unit;(void)id;return ref; }
int SzEffect_GetRef2(int unit,int ref,void *p) { (void)unit;(void)ref;memset(p,0,12);return 0; }
int SzView_GetCP(int view) { (void)view;return (int)camera; }
float *SzView_GetSP(int view) { (void)view;return camera; }

void dotr_battle_jitter_emit(const dotr_battle_jitter_t *d) {
    if (!d->sine || !d->samples || d->frame>=8 ||
        (d->pattern<DOTR_JITTER_TURN_ROW && d->turn!=0 && d->turn!=5) ||
        d->base<0 || d->base+d->count>76 || !d->count || d->additive>1 ||
        (d->pattern<DOTR_JITTER_SWAY0 && d->count>10) ||
        d->pattern>DOTR_JITTER_SWAY2 ||
        (d->pattern==DOTR_JITTER_SMOKE && (!d->additive || d->turn)))
        ++failures;
    if (d->pattern>=DOTR_JITTER_SWAY0) {
        if (d->turn || !d->additive ||
            d->count!=(d->pattern==DOTR_JITTER_SWAY0 ? 6 : d->pattern==DOTR_JITTER_SWAY1 ? 18 : 12))
            ++failures;
        patterns |= 1u<<d->pattern;
    } else if (d->pattern>=DOTR_JITTER_TURN_ROW) {
        if (!d->turn || d->turn>65535 || d->additive ||
            d->count!=(d->pattern==DOTR_JITTER_TURN_ROW ? 7 : d->pattern==DOTR_JITTER_DARK_ROW ? 4 : 6))
            ++failures;
        patterns |= 1u<<d->pattern;
    }
    if (d->rgba[3] && d->half) particles+=d->count;
}

#define ENTRY(m) extern int dotr_play_##m(void *,int)
ENTRY(b276); ENTRY(b278); ENTRY(b515); ENTRY(b548); ENTRY(b595); ENTRY(b618);
ENTRY(b008); ENTRY(b086); ENTRY(b517); ENTRY(b038); ENTRY(b356);
ENTRY(b350); ENTRY(b538); ENTRY(b636);
static int (*const play[])(void *,int)={
    dotr_play_b008,dotr_play_b086,dotr_play_b038,dotr_play_b276,dotr_play_b278,dotr_play_b356,dotr_play_b515,
    dotr_play_b517,dotr_play_b548,dotr_play_b595,dotr_play_b618,dotr_play_b350,dotr_play_b538,dotr_play_b636
};
enum { MEMBERS=sizeof(play)/sizeof(play[0]) };
volatile unsigned frames[MEMBERS], peaks[MEMBERS], draws[MEMBERS];
__attribute__((noinline)) int node_result(void) { return failures!=0; }
int main(void) {
    for (unsigned m=0; m<MEMBERS; ++m) {
        seed=1;
        patterns=0;
        memset(work,0,sizeof(work));
        play[m](work,0);
        for (unsigned t=1; t<=1200; ++t) {
            particles=0;
            int status=play[m](work,-1);
            if (particles>peaks[m]) peaks[m]=particles;
            draws[m]+=particles;
            if (status==8) { frames[m]=t; break; }
        }
        if (!frames[m] || !draws[m] || peaks[m]>704) ++failures;
        if (play[m]==dotr_play_b350 && (frames[m]!=260 || patterns!=
            ((1u<<DOTR_JITTER_TURN_ROW)|(1u<<DOTR_JITTER_DARK_ROW)|(1u<<DOTR_JITTER_BACK_ROW)))) ++failures;
        if (play[m]==dotr_play_b538 && (frames[m]!=372 || patterns!=(1u<<DOTR_JITTER_TURN_ROW))) ++failures;
        if (play[m]==dotr_play_b636 && (frames[m]!=355 || patterns!=(7u<<DOTR_JITTER_SWAY0))) ++failures;
    }
    return node_result();
}
