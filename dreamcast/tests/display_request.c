#include "common.h"
#include "dreamcast/scanout.h"
static volatile unsigned cases, failures;
static int stage, width, height, base, format, brightness;
s32 RhBase_GetScreenSize(s32 *w,s32 *h) {
    failures += stage++ != 0;
    *w=width; *h=height; return 1;
}
s32 RhBase_GetBufferFormatEx(s32 back,s32 *addr,s32 *psm,s32 *pitch) {
    failures += stage++ != 1 || back!=0 || pitch!=0;
    *addr=base; *psm=format; return 1;
}
void dotr_set_scanout(int w,int h,int addr,int psm,int alpha) {
    failures += stage++ != 2 || w!=width || h!=height || addr!=base ||
                psm!=format || alpha!=brightness;
}
__attribute__((noinline)) int dotr_display_result(void) { return failures!=0; }
int main(void) {
    for (int i=0; i<4; ++i) {
        width=i&1 ? 640 : 512; height=i&1 ? 480 : 448;
        base=256*(i+1); format=3*i; brightness=i>=2 ? 127 : 255;
        stage=0; func_00100610(i>=2 ? -1 : 0);
        failures += stage!=3;
        ++cases;
    }
    return dotr_display_result();
}
