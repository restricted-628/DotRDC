/* Each build exercises the private callee in the actual module. */
#include DOTR_MODULE_SOURCE
static volatile unsigned cases, failures;
__attribute__((noinline)) int dotr_local_color_result(void) { return failures != 0; }
int main(void) {
    for (unsigned n=0; n<4; ++n) {
        _Alignas(8) u8 packet[120];
        u8 input[4] = {2+n, 10+n, 80+n, 128+n};
        u8 expected[8] = {input[2],input[1],input[0],input[3],0,0,128,63};
        __builtin_memset(packet,0x5a,sizeof(packet));
        DOTR_LOCAL_COLOR(packet,input);
        for (unsigned i=0; i<sizeof(packet); ++i) {
            unsigned field=(i+8)%24;
            u8 byte=i>=16 && i<96 && field<8 ? expected[field] : 0x5a;
            failures += packet[i]!=byte;
        }
        ++cases;
    }
    return dotr_local_color_result();
}
