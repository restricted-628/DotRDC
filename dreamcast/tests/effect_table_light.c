/* Target witness: actual b360 light setup, flag test and game RNG. Expected
   object images come from the independent retail-input oracle, not tables.o. */
#include "common.h"
extern s32 func_01E03D40_b360(void *, s32, f32);
extern const u8 light_expected[2][1120];
extern const u32 next_rand[2];
static _Alignas(16) u8 buffer[16+1120+16];
static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures += !ok; }
__attribute__((noinline)) int light_result(void) { return failures != 0; }
int main(void) {
    for(int mode=0; mode<2; ++mode) {
        u8 *obj=buffer+16;
        for(unsigned i=0; i<sizeof buffer; ++i) buffer[i]=0xa5;
        *(u32 *)(obj+4)=mode ? 0x80000000u : 0;
        func_0019A5B0(0x7231+mode);
        check(func_01E03D40_b360(obj, 7+mode, mode ? 2.5f : -4.0f)==0);
        for(unsigned i=0; i<1120; ++i) check(obj[i]==light_expected[mode][i]);
        for(unsigned i=0; i<16; ++i) {
            check(buffer[i]==0xa5);
            check(obj[1120+i]==0xa5);
        }
        check((u32)func_0019A5C8()==next_rand[mode]);
    }
    return light_result();
}
