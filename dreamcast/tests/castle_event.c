/* Intercept only the final model submission; use actual slots, flags and event loop. */
#include "common.h"

typedef struct { s32 scene_case, packet, model, positioned; u32 xyzw[4]; } Draw;
static Draw draws[256];
static s32 count, failures, ends[5], which;
static _Alignas(16) u8 slots[40][0x220];

s32 __wrap_SzModel_DrawWithOutCalc_Pipe(s32 packet, s32 id, s32 pos, s32 rot,
                                        s32 scale, s32 header, s32 flags) {
    if (count >= 256 || rot || scale || header || flags) { ++failures; return packet; }
    Draw *p=&draws[count++];
    p->scene_case=which; p->packet=packet; p->model=id; p->positioned=pos!=0;
    if (pos) __builtin_memcpy(p->xyzw,(const void *)pos,16);
    return packet+16;
}

__attribute__((noinline)) int castle_done(void) { return failures; }
int main(void) {
    for (which=0; which<5; ++which) {
        eventLoadedScene=which==3 ? 1 : 2;
        for (int i=0; i<40; ++i) {
            modelSlots[34+i]=(Obj_0031ABB0 *)slots[i];
            /* One mixed scene with missing, hidden and not-yet-loaded slots. */
            SzModel_SetDrawFlag(34+i,which!=4 && !(which==1 && i%5==1));
            slots[i][0x1f2]=(which==1 && i%5==2) || which==2 ? 0xff : 0;
            if (which==1 && i%5==3) modelSlots[34+i]=0;
        }
        ends[which]=SzEvent_Draw_Pipe(0x1000);
    }
    return castle_done();
}
