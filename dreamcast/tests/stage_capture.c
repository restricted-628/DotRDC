/* Both paths see the same original stage, light and water tables. Compare
 * every placement, shadow/mirror request and draw-time mutation in order. */
#include "common.h"
#include "dreamcast/battle_stage.h"
#include <errno.h>

extern int battleLoadedStage;
extern int entries[] __asm__("_battleState");
extern s8 chRate,chFlip;
extern u8 battleStageSoundOn;
static volatile unsigned checks, errors, draws, digest;
static unsigned total, hash=2166136261u, paused, hidden, fail, pause_rng;
static float frames[20];
static int length=31;
static u8 units[2][0x48];
static void check(int ok) { ++checks; if(!ok) ++errors; }
static void mix(unsigned x) { hash=(hash^x)*16777619u; }
static void words(const void *p, unsigned n) {
    mix(p ? n : 0);
    if(p) for(unsigned i=0;i<n;++i) {
        unsigned value;
        __builtin_memcpy(&value,(const char *)p+i*4,4);
        mix(value);
    }
}
s32 SzModel_GetDrawFlag(s32 i) { check(i==8); return !hidden; }
s32 SzModel_SetDrawFlag(s32 i,s32 on) { mix(i); mix(on); return 0; }
s32 SzModel_GetPauseFlag(s32 i) { return paused; }
s16 SzModel_GetModelNo(s32 i) { return 200+i-8; }
s32 SzModel_IsModelDisp(s32 i) { return i!=19 || paused; }
s32 SzModel_GetPos(s32 i,void *p) {
    float v[]={1.0f,3.5f,4.0f,1.0f}; __builtin_memcpy(p,v,sizeof(v)); return 0;
}
s32 SzModel_GetRot(s32 i,void *p) {
    int v[]={1,i,3,4}; __builtin_memcpy(p,v,sizeof(v)); return 0;
}
f32 SzModel_GetAnimFrame(s32 i) { return frames[i]; }
s32 SzModel_GetAnimFrameMax(s32 i,s32 a) { return length; }
s32 SzModel_SetAnimFrame(s32 i,f32 f) { mix(i); words(&f,1); frames[i]=f; return 1; }
s32 SzDuel_GetUnit(s32 side,s32 index) { return (s32)units[side]; }
s32 func_001A23B0(f32 f) { return (s32)f; }
s32 func_0019A5C8(void) { mix(123); return pause_rng ? 0x50000000 : 0; }
u8 SzEffect_GetBlackOutForBattle(void) { return 97; }
void SzEffect_SetStraightLightForMonster(s32 v) { mix(1); words((void *)v,12); }
void SzEffect_SetStraightLightForBattle(s32 v) { mix(2); words((void *)v,12); }
void SzEffect_SetIntensityForMonster(s32 v) { mix(3); words((void *)v,3); }
void SzEffect_SetIntensityForBattle(s32 v) { mix(4); words((void *)v,3); }
void SzEffect_SetIntensityOnly(s32 i,f32 v) { mix(i); words(&v,1); }
s32 SzSound_PlaySE(s32 i,s32 cue) { mix(cue); return 0; }
s32 SzSound_StereoPlaySE(s32 i,s32 a,s32 b) { mix(a); mix(b); return 0; }

static int visit(void *ctx,const dotr_stage_draw_t *d) {
    check(ctx==frames && d->slot>=7 && d->slot<20);
    ++total;
    mix(d->kind); mix(d->slot);
    words(d->position,3); words(d->rotation,3); words(d->scale,3);
    words(&d->plane,1); words(&d->distance,1); words(frames+d->slot,1);
    return fail && d->slot==13 ? -EIO : 0;
}
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
s32 SzModel_DrawWithOutCalc_Pipe(s32 p,s32 i,s32 x,s32 r,s32 s,s32 h,s32 f) {
    check(!h && !f);
    visit(frames,&(dotr_stage_draw_t){.slot=i,.position=(void *)x,.rotation=(void *)r,.scale=(void *)s});
    return p+1;
}
s32 lSzBattle_DrawFakeShadow(s32 p,s32 i,s32 j,f32 y,f32 d) {
    check(j==-1);
    visit(frames,&(dotr_stage_draw_t){.kind=DOTR_STAGE_SHADOW,.slot=i,.plane=y,.distance=d});
    return p+1;
}
s32 lSzBattle_DrawFakeMirror(s32 p,s32 i) {
    visit(frames,&(dotr_stage_draw_t){.kind=DOTR_STAGE_MIRROR,.slot=i});
    return p+1;
}
#endif
__attribute__((noinline)) void stage_result(void) { __asm__ volatile("nop"); }
int main(void) {
    units[0][0x46]=17; units[1][0x46]=18;
    for(int stage=0;stage<10;++stage) for(int i=0;i<12;++i) {
        battleLoadedStage=stage;
        entries[0]=0; entries[1]=i&1 ? 0x101 : -1;
        hidden=i==0; paused=i%4==0; pause_rng=i&1;
        battleStageSoundOn=1; chRate=54+i%11; chFlip=1;
        for(int j=0;j<20;++j) frames[j]=j==9 ? (i&1 ? 220 : 20) : 5;
        unsigned before=total;
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
        int n=SzBattle_DrawStage_Pipe(0);
        check(n==total-before);
#else
        check(!dotr_battle_capture_stage(visit,frames));
#endif
        check(hidden ? total==before : total>=before+12);
        mix(chRate); mix(chFlip); mix(battleStageSoundOn);
    }
    draws=total; digest=hash;
#ifndef DOTR_DC_LEGACY_SCREEN_TEST
    battleLoadedStage=10;
    check(dotr_battle_capture_stage(visit,frames)==-ERANGE && total==draws);
    battleLoadedStage=4;
    check(dotr_battle_capture_stage(NULL,frames)==-EINVAL);
    fail=1;
    check(dotr_battle_capture_stage(visit,frames)==-EIO && frames[13]==5);
    length=0;
    check(dotr_battle_capture_stage(visit,frames)==-ENODATA && frames[13]==5);
#endif
    stage_result();
    return 0;
}
