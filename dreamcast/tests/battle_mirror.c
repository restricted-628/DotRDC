/* Compare the game mirror routine and retained scene on the same SH-4
 * state. The view and packet endpoints are controlled, not a PVR render. */
#include "common.h"
#include "dreamcast/battle_stage.h"
#include <errno.h>
#define memcpy __builtin_memcpy
#define memset __builtin_memset
#define memcmp __builtin_memcmp

extern int battleLoadedStage, entries[] __asm__("_battleState");
extern s16 sTrimX[4], sTrimY[4], sFlipX, sFlipY;
extern float D_00292310[4][4];
static volatile unsigned checks, errors, first;
#define CHECK(x) do { ++checks; if (!(x)) { if (!errors) first=__LINE__; ++errors; } } while (0)
static unsigned tick, rng, layers, visible;
static u8 unit[2][0x48], alpha[2];
static float distance, origin[4], power[2], light[3];
static dotr_battle_mirror_t expected;
s32 viewStackIndex;

s32 SzGame_GetFrameCount(void) { return tick; }
s32 SzModel_GetPauseFlag(s32 i) { CHECK(i==8); return tick%13==0; }
s32 func_0019A5C8(void) { rng=rng*1664525u+1013904223u; return rng>>1; }
Vec4f *SzView_GetSP(s32 v) { return (Vec4f *)origin; }
f32 RhGeom_GetVectorScalor(const void *v) { return distance; }
void RhGeom_NormalizeVector(void *storage) {
    float *p=storage;
    CHECK(p[0]==0 && p[2]==0 && p[1]!=0);
    p[1]=p[1]>0 ? 1 : -1;
}
f32 RhGeom_InnerProduct(f32 *a,f32 *b) { return a[1]*b[1]; }
s32 RhView_PushFakeMirror(f32 *c,f32 *n,void *output) {
    CHECK(!viewStackIndex && c[0]==0 && c[1]==-8 && c[2]==0 && n[1]==1);
    memset(output,0,0x90);
    ((float *)output)[17]=-16-origin[1];
    ((float *)output)[21]=1;
    ((int *)output)[32]=1234;
    return ++viewStackIndex;
}
s32 RhView_PopFakeMirror(void *view) { CHECK(viewStackIndex==1); viewStackIndex=0; memset(view,0,0x90); return 1; }
s32 RhView_Modify(void *view) { return 1; }
s32 SzDuel_GetUnit(s32 side,s32 i) { return side==1 && tick%17==0 ? 0 : (s32)unit[side]; }
s32 SzModel_IsModelDisp(s32 i) { return i==20 || tick%7; }
s32 SzModel_GetRgba(s32 i,void *out) { ((u8 *)out)[3]=alpha[i-20]; return 2; }
s32 SzModel_SetRgba(s32 i,s32 mode,const void *color) { return 1; }
s32 SzModel_GetIntensityOnly(s32 i,f32 *v) { *v=power[i-20]; return 1; }
s32 SzModel_SetIntensityOnly(s32 i,float v) { power[i-20]=v; return 1; }
s32 SzModel_GetIntensity(s32 i,f32 *v) { memcpy(v,light,12); return 1; }
s32 SzModel_SetIntensity(s32 i,f32 *v) { memcpy(light,v,12); return 1; }
s32 SzModel_DrawWithOutCalc_Pipe(s32 p,s32 slot,s32 x,s32 r,s32 s,s32 h,s32 f) {
    if (slot==20 || slot==21) expected.actor_alpha[expected.count-1]=power[slot-20]*128;
    if (slot==16) memcpy(expected.light,light,12);
    expected.slots[expected.count++]=slot;
    return p;
}
s32 ExSortPrim_Pipe(s32 p,s32 prim,s32 ot,s32 z) {
    const u8 *q=(const u8 *)prim;
    const u16 *a=(const u16 *)(q+32), *b=(const u16 *)(q+48);
    int dx=((int)a[0]-0x6b98)/16;
    CHECK(a[1]==0x7198 && b[0]==0x9458+dx*16);
    expected.layer[layers].x_offset=dx;
    expected.layer[layers].bottom_offset=((int)b[1]-0x8e58)/16;
    expected.layer[layers++].opacity=q[19];
    return p+1;
}
s32 ExAssignAlpha(void *p,s64 a) { return 1; }
void *ExDitherMode_Pipe(void *p,s32 on) { return p; }
s32 RhBase_AssignRenderFrame(s32 a,s32 b,s32 c) { return 1; }
void *RhBase_ClearRenderFrame(u8 *p,u8 *c) { return p; }
void *RhBase_DisableRenderFrame(void *p) { return p; }
void *RhBase_EnableRenderFrame(void *p) { return p; }
void RhBase_FreeRenderFrame(void) {}
s32 RhBase_GetTextureInfoForRender(void *a,void *b) { memset(a,0,8); return 1; }
void *RhBase_MaskFBuffer(void *p,u32 mask) { return p; }
s32 RhBase_SetZBufferMode(s32 p,s32 w) { return p; }
s32 RhText_SetTextureFlush(s32 p) { return p; }
s32 RhView_SendViewParameters(s32 p) { return p; }

typedef struct { s16 x[4], y[4], dx, dy; unsigned seed; } Ripple;
static Ripple snapshot(void) {
    Ripple r={.dx=sFlipX,.dy=sFlipY,.seed=rng};
    memcpy(r.x,sTrimX,8); memcpy(r.y,sTrimY,8);
    return r;
}
__attribute__((noinline)) void mirror_result(void) { __asm__ volatile("nop"); }
int main(void) {
    dotr_battle_mirror_t got;
    for (int i=0;i<4;++i) {
        float *p=D_00292310[i];
        CHECK(p[0]==(i<2?-300:300) && p[1]==-8 && p[2]==(i==1||i==2?300:-300));
    }
    battleLoadedStage=4;
    unit[0][0x46]=20; unit[1][0x46]=21;
    power[0]=power[1]=1;
    int slots[2]={-2,-2};
    entries[0]=entries[1]=0;
    CHECK(dotr_battle_actor_slots(slots)==-ESTALE && slots[0]==-2 && slots[1]==-2);
    entries[1]=-1;
    unit[0][0x46]=19;
    CHECK(!dotr_battle_actor_slots(slots) && slots[0]==-1 && slots[1]==-1);
    tick=1;
    CHECK(dotr_battle_actor_slots(slots)==-ESTALE);
    tick=0;
    unit[0][0x46]=20;
    CHECK(!dotr_battle_actor_slots(slots) && slots[0]==20 && slots[1]==-1);
    entries[0]=-1;
    origin[1]=40; viewStackIndex=1;
    CHECK(dotr_battle_capture_mirror(&got)==-EBUSY && viewStackIndex==1);
    viewStackIndex=0;
    for (tick=0;tick<256;++tick) {
        origin[1]=tick%11 ? 40 : -20;
        distance=tick%3==0?90:tick%3==1?300:650;
        entries[0]=tick%5?0:-1; entries[1]=tick%4?257:-1;
        alpha[0]=tick%2 ? 128 : 32; alpha[1]=tick%129;
        Ripple before=snapshot();
        memset(&expected,0,sizeof expected);
        layers=0;
        int n=lSzBattle_DrawFakeMirror(0,15);
        CHECK(n==layers && (n==0 || n==5) && !viewStackIndex);
        Ripple after=snapshot();
        memcpy(sTrimX,before.x,8); memcpy(sTrimY,before.y,8);
        sFlipX=before.dx; sFlipY=before.dy; rng=before.seed;
        int rc=dotr_battle_capture_mirror(&got);
        Ripple actual=snapshot();
        CHECK(rc==(n!=0) && !viewStackIndex && !memcmp(&actual,&after,sizeof actual));
        if (rc==1) {
            ++visible;
            expected.eye[1]=-16-origin[1]; expected.direction[1]=1; expected.roll=1234;
            CHECK(!memcmp(&got,&expected,sizeof got));
        }
    }
    CHECK(visible==232);
    mirror_result();
    return !!errors;
}
