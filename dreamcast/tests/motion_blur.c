/* Real effect dispatch, allocation, drawing and cancellation; intercept
 * only unit lookup, display/cache state and the final model submitters. */
#include "common.h"
#include "battle/model_blur_layout.h"
#include "battle/model_blur_pool.inc"
#include "battle/model_blur_draw.inc"
#include "battle/effect_motion_blur.inc"

Obj_0031ABB0 *modelSlots[84];
DotrEffectState dotrEffectState;
s32 motionBlurMode;
static _Alignas(16) View_001EDFD0 model, live;
static volatile unsigned checks, failures, first_failure;
static int lookup, last_side, last_unit, visible, cache, draws;
static struct {
    s32 cursor, model, mode;
    View_001EDFD0 pose;
} calls[4];

static void check(unsigned ok, unsigned line) {
    ++checks;
    if (!ok) {
        if (!failures) first_failure = line;
        ++failures;
    }
}
#define CHECK(e) check(!!(e), __LINE__)
s32 SzDuel_GetUnitModelID(s32 side, s32 unit) {
    ++lookup; last_side = side; last_unit = unit;
    return unit == 9 ? -1 : 7;
}
s32 SzModel_IsModelDisp(s32 index) { CHECK(index == 7); return visible; }
void SzModel_SetDrawCache(s32 value) { CHECK(value == 0); ++cache; }
static s32 capture(s32 packet, s32 index, s32 flags, s32 mode) {
    CHECK(flags == (s32)0x80fffff5 && motionBlurMode == mode && draws < 4);
    if (draws < 4) {
        calls[draws].pose = model;
        calls[draws].cursor = packet;
        calls[draws].model = index;
        calls[draws].mode = mode;
    }
    ++draws;
    return packet + 16;
}
s32 SzModel_Draw_Pipe(s32 p, s32 i, s32 a, s32 b, s32 c, s32 d, s32 flags) {
    CHECK(!(a|b|c|d)); return capture(p,i,flags,1);
}
int SzModel_ExSort_Pipe(int p,int i,int a,int b,int c,int d,int flags) {
    CHECK(!(a|b|c|d)); return capture(p,i,flags,2);
}
static void pose(unsigned n) {
    for (unsigned i=0; i<64; ++i) model.pad000[i] = n+i;
    for (unsigned i=0; i<2; ++i) {
        model.pos[i]=(Vec3_001EDFD0){n+3*i,n+3*i+1,n+3*i+2};
        model.level[i]=n+i;
    }
    model.style=n&3;
    model.color=(Color_001EDFD0){n,n+3,n+6,n+9};
}
static void check_pose(unsigned i, unsigned n) {
    CHECK(calls[i].model==7);
    for(unsigned j=0;j<64;++j) CHECK(calls[i].pose.pad000[j]==n+j);
    for(unsigned j=0;j<2;++j) {
        CHECK(calls[i].pose.pos[j].x==n+3*j && calls[i].pose.pos[j].y==n+3*j+1 &&
              calls[i].pose.pos[j].z==n+3*j+2 && calls[i].pose.level[j]==n+j);
    }
}
__attribute__((noinline)) int dotr_blur_result(void) { return failures!=0; }
int main(void) {
    u8 first[6]={9,4,8,12,16,9}, last[6]={9,12,20,28,36,9};
    visible=1;
    reset_model_blurs();
    for(unsigned i=0;i<32;++i) CHECK(motionBlurs[i].index==-1);
    CHECK(!SzEffect_ReqMotionBlur2(-1,1,0,0,0,0));
    CHECK(!SzEffect_ReqMotionBlur2(0x300,1,0,0,0,0));
    CHECK(!SzEffect_ReqMotionBlur2(0x10b,1,0,0,0,0) && !lookup);
    CHECK(!SzEffect_ReqMotionBlur2(0x209,1,0,0,0,0) && lookup==1);
    CHECK(!SzEffect_ReqMotionBlur2(0x20a,1,0,0,0,0));
    modelSlots[7]=(void *)&model;
    model.kind=3;
    CHECK(!SzEffect_ReqMotionBlur2(0x20a,1,0,0,0,0));
    model.kind=4; pose(5); effectSource=0x20a;
    func_001F7170(2,-1,(s32)(first+1),last+1,0);
    CHECK(last_side==2 && last_unit==10 && motionBlurs[1].index==7);
    CHECK(motionBlurs[1].style==1 && motionBlurs[1].timer==0);
    first[1]=last[1]=0xff; /* colours must already belong to the trail */
    model.kind=5; pose(8);
    CHECK(SzEffect_ReqMotionBlur2(0x20a,1,3,0,0,0));
    CHECK(motionBlurs[2].target.a==0 && motionBlurs[2].color.a==17);
    pose(12); live=model;
    CHECK(SzModel_DrawMotionBlur_Pipe(0x100,7)==0x120 && draws==2 && cache==2);
    check_pose(0,8); check_pose(1,5);
    CHECK(calls[0].cursor==0x100 && calls[1].cursor==0x110);
    CHECK(calls[0].pose.style==3 && calls[1].pose.style==1);
    CHECK(calls[0].pose.color.r==8 && calls[1].pose.color.r==4);
    CHECK(!__builtin_memcmp(&model,&live,sizeof(model)) && !motionBlurMode);
    CHECK(motionBlurs[2].index==-1 && motionBlurs[1].timer==1);
    CHECK(SzModel_DrawMotionBlur_Pipe(0x120,-1)==0x120 && draws==2);
    CHECK(SzModel_DrawMotionBlur_Pipe(0x120,7)==0x130);
    Color_001EDFD0 midpoint={8,14,20,26};
    CHECK(!__builtin_memcmp(&midpoint,&calls[2].pose.color,4) && motionBlurs[1].index==-1);
    CHECK(!__builtin_memcmp(&model,&live,sizeof(model)));
    draws=0;
    func_001F7170(0,2,0,0,1);
    CHECK(SzModel_DrawMotionBlur_Pipe(0x200,7)==0x200 && !draws);
    CHECK(SzModel_DrawMotionBlur_Pipe(0x200,-1)==0x210 && draws==1 && calls[0].mode==2);
    CHECK(calls[0].pose.color.r==255 && calls[0].pose.color.a==255);
    for(unsigned i=1;i<32;++i) CHECK(SzModel_ReqMotionBlur(7,3,1,0,0,0));
    CHECK(!SzModel_ReqMotionBlur(7,3,1,0,0,0) && motionBlurs[0].index==-1);
    SzModel_CancelMotionBlur(6);
    CHECK(motionBlurs[31].index==7);
    SzModel_CancelMotionBlur(7);
    CHECK(motionBlurs[1].index==-1 && motionBlurs[31].index==-1);
    CHECK(SzModel_ReqMotionBlur(7,4,0,0,0,0)); visible=0;
    CHECK(SzModel_DrawMotionBlur_Pipe(0x200,7)==0x200 && motionBlurs[1].index==-1);
    CHECK(SzModel_ReqMotionBlur(7,4,0,0,0,0)); SzModel_CancelMotionBlur(-1);
    CHECK(motionBlurs[1].index==-1);
    return dotr_blur_result();
}
