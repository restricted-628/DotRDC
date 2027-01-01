#ifndef DOTR_KOS_SFX_RING_RATE_H
#define DOTR_KOS_SFX_RING_RATE_H

#include <stdbool.h>
#include <stdint.h>
#include "aica_pitch.h"

enum {
    DOTR_SFX_SLOW_RING = 6144, DOTR_SFX_LOW_RING = 8192,
    DOTR_SFX_MID_RING = 12288, DOTR_SFX_HIGH_RING = 16384
};

struct dotr_sfx_ring_rate {
    uint32_t hz, word, bound_hz, frames;
};

static uint64_t dotr_sfx_ring_travel(uint32_t bound_hz,uint64_t elapsed) {
    return elapsed>=1000 ? UINT64_MAX : (bound_hz*(elapsed+1)+999)/1000+2;
}

/* Use the AICA OCT/FNS ratio without truncating fractional steps at
 * negative octaves. Round up and allow 2% clock margin. */
static bool dotr_sfx_ring_rate_plan(uint32_t hz,uint32_t reserve_ms,
                                   struct dotr_sfx_ring_rate *out) {
    if(!hz || hz>48000 || !out) return false;
    uint32_t word=calc_aica_pitch(hz);
    unsigned octave=(word>>11)&15;
    unsigned mantissa=1024+(word&1023);
    uint32_t numerator=44100u*mantissa;
    uint32_t denominator=1024u;
    if(octave&8) denominator<<=16-octave;
    else numerator<<=octave;
    uint32_t rate=(numerator+denominator-1)/denominator;
    uint32_t bound=(rate*102u+99u)/100u;
    uint64_t travel=dotr_sfx_ring_travel(bound,reserve_ms);
    uint32_t frames=travel<DOTR_SFX_LOW_RING/2 ? DOTR_SFX_LOW_RING : DOTR_SFX_HIGH_RING;
    if(travel>=frames/2) return false;
#ifdef DOTR_DC_MONSTER_POOL
    /* Only shrink pooled rings if each half still covers replacement plus
     * two extra worker observations. DMA alternates aligned halves and
     * cursor arithmetic uses the actual loop length, including wrap. */
    uint64_t padded=dotr_sfx_ring_travel(bound,(uint64_t)reserve_ms+2*STAGE_OBSERVE_MS);
    if(padded<DOTR_SFX_SLOW_RING/2) frames=DOTR_SFX_SLOW_RING;
    else if(frames==DOTR_SFX_HIGH_RING && padded<DOTR_SFX_MID_RING/2)
        frames=DOTR_SFX_MID_RING;
#endif
    *out=(struct dotr_sfx_ring_rate){hz,word,bound,frames};
    return true;
}

#endif
