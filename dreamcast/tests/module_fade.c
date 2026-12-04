/* Test the native body directly, or include the complete owning overlay.
 * Only draw-queue submission is replaced; the resident helpers are real. */
#ifdef DOTR_FADE_MODULE
#include DOTR_FADE_MODULE
#else
#include "common.h"
#define DOTR_LOCAL_FADE DOTR_FADE_ENTRY
#include DOTR_FADE_SOURCE
#undef DOTR_LOCAL_FADE
#endif
static volatile unsigned cases, failures;
static int packets, split, edge_alpha, flat_alpha, after_flags, extent;
static u32 word32(u8 *p) { u32 v; __builtin_memcpy(&v,p,4); return v; }
static u16 word16(u8 *p) { u16 v; __builtin_memcpy(&v,p,2); return v; }
void ExSortPrim(void *packet, s32 ot, s32 depth) {
    u8 *p=packet;
    failures += ot!=27 || depth!=0 || packets>(split!=0) || word16(p)!=8
        || word16(p+2)!=0x214 || word32(p+8)!=0x41414141
        || word32(p+80)!=0x48 || word32(p+84)!=0;
    for (int i=0; i<4; ++i) {
        int lower=i>=2;
        int y=split ? (packets ? 32768+extent*lower : 32768-extent*!lower)
                    : (lower ? 0x8e00 : 0x7200);
        int a=split ? (packets ? (lower?edge_alpha:128) : (lower?128:edge_alpha))
                    : ((after_flags&(lower?32:64))?0:flat_alpha);
        u8 *v=p+16+i*16;
        failures += (word32(v)&0xffffff)!=0xffffff || v[3]!=a
            || word32(v+4)!=0x3f800000u || word16(v+8)!=(i%2?0x9400:0x6c00)
            || word16(v+10)!=y || (word32(v+12)&0xffffff)!=0xffffff;
    }
    ++packets;
}
__attribute__((noinline)) int dotr_fade_result(void) { return failures!=0; }
int main(void) {
    for (int flags=0; flags<256; ++flags) for (int state=0; state<4; ++state) {
        u8 timer[8]={state==0?0:state==2?2:9,state==1,16,37,flags,71,73,79};
        int runs=state>=2, cur=timer[0]-runs, mode=flags&7;
        flat_alpha=mode==1?8*cur:mode==2?8*(16-cur):128;
        after_flags=flags;
        if (runs && cur==1 && (flags&128)) {
            cur=16; after_flags=(flags&1)?2:1;
        }
        if (after_flags&8) flat_alpha/=2;
        split=after_flags&16;
        int elapsed=16-cur;
        edge_alpha=elapsed>8 ? 16*(elapsed/2) : 0;
        extent=896*(elapsed>8 ? 8 : elapsed);
        packets=0;
        int r=DOTR_FADE_ENTRY(timer,27);
        ++cases;
        failures += r!=runs || packets!=runs*(1+!!split) || timer[0]!=cur
            || timer[1]!=0 || timer[2]!=16 || timer[3]!=37 || timer[4]!=after_flags
            || timer[5]!=71 || timer[6]!=73 || timer[7]!=79;
    }
    return dotr_fade_result();
}
