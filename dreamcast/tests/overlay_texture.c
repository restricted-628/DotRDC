/* SH-4 simulator: actual resident packet writer, through the module import. */
#include "common.h"

static volatile unsigned cases, failures;
static unsigned packet_reads, record_reads, mode_reads;
static _Alignas(16) u64 packet[12], descriptor[12], expected[12];
u8 mainDrawList[32];

static void *read_packet(void) { ++packet_reads; return packet; }
static s32 read_mode(s32 n) { ++mode_reads; return n; }
static s32 word(s32 address) { ++record_reads; return address; }
static void *pointer(void *address) { ++record_reads; return address; }

__attribute__((noinline)) int dotr_texture_result(void) { return failures != 0; }
int main(void) {
    u8 *list=ExGetMyOT();
    ++cases;
    failures += list != mainDrawList || list != func_00207500();
    const u64 reg[]={0,0x48,0x8000000042ULL,0x89765432abcdef01ULL};
    for(unsigned index=0;index<3;++index) for(unsigned enable=0;enable<2;++enable)
    for(unsigned j=0;j<sizeof(reg)/sizeof(reg[0]);++j) {
        for(unsigned i=0;i<12;++i) packet[i]=0x357ada25d15c0000ULL+i;
        packet[0]=index|((u64)(0xa081u+0x20u*enable)<<16);
        __builtin_memcpy(expected,packet,sizeof(packet));
        expected[0]|=(u64)0x0200<<16;
        expected[2+index]=reg[j];
        failures+=func_002086D0(packet,reg[j])!=1 || __builtin_memcmp(expected,packet,sizeof(packet))!=0;
        ++cases;
        if(enable) {
            expected[0]|=(u64)0x4000<<16;
            expected[5+index]=reg[j];
        }
        failures+=func_00208CB0(packet,reg[j])!=(s32)enable || __builtin_memcmp(expected,packet,sizeof(packet))!=0;
        ++cases;
    }
    const s32 modes[] = {-1, 0, 1, 2, 7, 8};
    descriptor[6] = 0xe8a1577d34b6c209ULL;
    descriptor[8] = 0x495ced0a751af5adULL;
    for (int repr=0; repr<3; ++repr) for (unsigned count=0; count<3; ++count)
    for (unsigned enabled=0; enabled<2; ++enabled) for (unsigned present=0; present<2; ++present)
    for (unsigned n=0; n<sizeof(modes)/sizeof(modes[0]); ++n) {
        s32 mode = modes[n], answer;
        void *p = present ? descriptor : NULL;
        for (unsigned i=0; i<12; ++i) packet[i] = 0x15730590d00dcafeULL+i;
        packet[0] = count | ((u64)(0x81u | enabled*0x20u) << 16);
        __builtin_memcpy(expected, packet, sizeof(packet));
        if (enabled && present) {
            expected[3+count] = descriptor[6];
            expected[4+count] = (descriptor[8] & ~(u64)0x1e0)
                | ((mode & 7u) << 6) | ((mode & 1u) << 5);
        }
        packet_reads = record_reads = mode_reads = 0;
        if (repr == 0) answer = func_00208700(read_packet(), pointer(p), read_mode(mode));
        else if (repr == 1) answer = func_00208700(read_packet(), word((s32)p), read_mode(mode));
        else answer = func_00208700(read_packet(), (u32)word((s32)p), read_mode(mode));
        ++cases;
        failures += answer != (enabled && present) || packet_reads != 1 || record_reads != 1
            || mode_reads != 1 || __builtin_memcmp(packet, expected, sizeof(packet)) != 0;
    }
    ++cases;
    failures += (u32)DOTR_OVERLAY_ADDRESS(0x8c123450u) != 0x8c123450u
        || (u32)DOTR_OVERLAY_ADDRESS(0xac123450u) != 0xac123450u;
    /* Check the actual float words, including invalid kinds and overlapping outputs. */
    const u32 tex64 = 0x42800000u, tex128 = 0x43000000u;
    const u32 dims[][2] = {
        {tex128,tex64}, {tex64,tex128}, {tex128,tex128}, {0x43800000u,tex64},
        {tex128,tex64}, {tex128,tex128}, {0x42000000u,tex128}, {tex128,tex64},
        {tex128,tex128}, {tex64,tex64}
    };
    for (int kind = -1; kind <= 10; ++kind) {
        union { f32 f[4]; u32 bits[4]; } output = {.bits={13,17,19,23}};
        u32 w = (u32)kind < 10 ? dims[kind][0] : 0;
        u32 h = (u32)kind < 10 ? dims[kind][1] : 0;
        func_00102210(kind, output.f+1, output.f+2);
        ++cases;
        failures += output.bits[1] != w || output.bits[2] != h
            || output.bits[0] != 13 || output.bits[3] != 23;
        func_00102210(kind, output.f+1, output.f+1);
        ++cases;
        failures += output.bits[1] != h;
    }
    return dotr_texture_result();
}
