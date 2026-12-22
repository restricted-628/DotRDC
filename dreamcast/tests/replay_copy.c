/* Aligned TA spans, legal short tails, and unaligned CPU fallbacks. */
#include "replay_copy.h"
volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)

static _Alignas(32) uint8_t src[8256], dst[8256], expected[8256];
__attribute__((noinline)) void replay_done(void) { __asm__ volatile(""); }

int main(void) {
    for(unsigned i=0; i<sizeof(src); ++i) src[i]=(i*73u)^(i>>8);
    static const unsigned lengths[]={0,1,7,8,24,31,32,63,64,72,96,128,160,8192};
    static const unsigned offsets[][2]={{0,0},{8,16},{1,0},{16,3}};
    for(unsigned i=0; i<sizeof(lengths)/sizeof(*lengths); ++i) {
        for(unsigned j=0; j<sizeof(offsets)/sizeof(*offsets); ++j) {
            const unsigned from=32+offsets[j][0], to=32+offsets[j][1];
            memset(dst,0x5a,sizeof(dst));
            memset(expected,0x5a,sizeof(expected));
            memcpy(expected+to,src+from,lengths[i]);
            dotr_replay_copy(dst+to,src+from,lengths[i]);
            CHECK(!memcmp(dst,expected,sizeof(dst)));
        }
    }
    replay_done();
    return errors!=0;
}
