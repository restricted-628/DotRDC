#include "common.h"
static volatile unsigned cases, failures;
__attribute__((noinline)) int dotr_quad_color_result(void) { return failures != 0; }
int main(void) {
    const u8 rgbaq[]={19,251,85,192,0,0,128,63};
    for (unsigned tex=0; tex<2; ++tex)
        for (int which=-1; which<=3; ++which)
            for (unsigned off=0; off<8; ++off)
                for (unsigned c=0; c<4; ++c) {
                    _Alignas(8) u8 packet[128],color[8];
                    __builtin_memset(packet,0xa5,sizeof(packet));
                    __builtin_memcpy(color+c,rgbaq,4);
                    int rv = tex ? GT4_IN_RGBA(packet+off,color+c,which)
                                 : G4_IN_RGBA(packet+off,color+c,which);
                    failures += rv!=0;
                    for (unsigned j=0; j<sizeof(packet); ++j) {
                        u8 expected=0xa5;
                        for (unsigned v=0; v<4; ++v) {
                            unsigned start=off+16+v*(tex?24:16);
                            if ((which==0 || (which==1 && v<2) || (which==2 && v>=2))
                                && j>=start && j<start+8)
                                expected=rgbaq[j-start];
                        }
                        failures += packet[j]!=expected;
                    }
                    ++cases;
                }
    return dotr_quad_color_result();
}
