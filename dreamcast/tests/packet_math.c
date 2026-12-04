#include "common.h"
static volatile unsigned failures, cases;
__attribute__((noinline)) int dotr_packet_result(void) { return failures != 0; }
int main(void) {
    u8 src[24], dst[24];
    const f32 v[4] = {123.75f, -41.875f, 32769.5f, -0.75f};
    const s16 expected[4] = {123, -41, -32767, 0};
    for (unsigned k = 0; k < 8; ++k) {
        __builtin_memcpy(src+k,v,16);
        for(int side=0; side<2; ++side) {
            for(unsigned j=0; j<24; ++j) dst[j] = 0x55;
            func_00106AB0(dst+k,src+k,side);
            for(unsigned j=0; j<24; ++j) {
                unsigned t=j-k-8*side;
                failures += dst[j] != (t<8 ? ((const u8 *)expected)[t] : 0x55);
            }
            ++cases;
        }
    }
    /* Compare the four recovered runtime helpers to independent compiler
     * runtime division and remainder, including nonzero high words. */
    volatile u64 numbers[] = {0,1,0x7fffffff,0xffffffff,0x123456789ULL,
                              0x7ffffffefffffff1ULL,0xf234567812345679ULL};
    volatile u64 divisors[] = {1,17,65537,0x80000001ULL,0x100000003ULL,
                               0x101223344ULL,0x1a0000000ULL,0x7123456789101234ULL};
    for (unsigned i=0;i<7;++i) for (unsigned j=0;j<8;++j) {
        u64 a=numbers[i],b=divisors[j];
        s64 c=(s64)a, d=j&1 ? -(s64)b : (s64)b;
        failures += func_001A1388(a,b)!=a/b || func_001A1908(a,b)!=a%b ||
                    func_001A0660(c,d)!=c/d || func_001A0CF8(c,d)!=c%d;
        ++cases;
    }
    /* Rectangle kinds with defined geometry; legacy extra argument must be
     * evaluated once, even though retail never consumes its incoming value. */
    struct {u32 before; s16 box[8]; u32 after;} r={0x11111111,{0},0x22222222};
    for(int i=0;i<5;++i) {
        int eval=0;
        if(i&1) dotr_rect2_extra_ptr(r.box,0x8d,i%3,(++eval,r.box));
        else dotr_rect2_extra_word(r.box,0x8d,i%3,++eval);
        failures += r.before!=0x11111111 || r.after!=0x22222222 || eval!=1 ||
                    r.box[0]!=32*(i%3) || r.box[1]!=128 || r.box[2]!=31 || r.box[3]!=127;
        ++cases;
    }
    return dotr_packet_result();
}
