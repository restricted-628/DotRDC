/* Include the full overlay so the private writer cannot be mistaken for a
 * resident stub. The surrounding game need not run for this packet check. */
#include DOTR_TEST_MODULE

static volatile unsigned cases, failures;
static _Alignas(16) u8 packet[144], expected_packet[144];
__attribute__((noinline)) int dotr_quad_result(void) { return failures != 0; }
int main(void) {
    const unsigned sources[]={0,15,30,32,33,34,35,36,55,56,80,129};
    for(unsigned n=0;n<sizeof(sources)/sizeof(sources[0]);++n) {
        for(unsigned k=0;k<sizeof(packet);++k)
            expected_packet[k]=packet[k]=(u8)(31*k+n*13);
        unsigned src=sources[n];
        for(unsigned v=0;v<4;++v) {
            unsigned dst=32+24*v;
            /* Original byte loads interleave with the destination stores. */
            expected_packet[dst]=expected_packet[src+2];
            expected_packet[dst+1]=expected_packet[src+1];
            expected_packet[dst+2]=expected_packet[src];
            expected_packet[dst+3]=expected_packet[src+3];
            const u32 one=0x3f800000;
            __builtin_memcpy(expected_packet+dst+4,&one,4);
        }
        DOTR_OVERLAY_QUAD_COLOR(DOTR_TEST_ALIAS,DOTR_TEST_LOCAL,packet+16,packet+src);
        failures+=__builtin_memcmp(packet,expected_packet,sizeof(packet))!=0;
        ++cases;
    }
    return dotr_quad_result();
}
