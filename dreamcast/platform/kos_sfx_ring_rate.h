#ifndef DOTR_KOS_SFX_RING_RATE_H
#define DOTR_KOS_SFX_RING_RATE_H

#include <stdbool.h>
#include <stdint.h>
#include "aica_pitch.h"

enum { DOTR_SFX_LOW_RING = 8192, DOTR_SFX_HIGH_RING = 16384 };

struct dotr_sfx_ring_rate {
    uint32_t hz, word, bound_hz, frames;
};

static uint64_t dotr_sfx_ring_travel(uint32_t bound_hz,uint64_t elapsed) {
    return elapsed>=1000 ? UINT64_MAX : (bound_hz*(elapsed+1)+999)/1000+2;
}

/* The pinned Flycast mixer applies this fixed-point phase step. Scale
 * the qualified 11,016 Hz profile's guard by the encoded step. */
static bool dotr_sfx_ring_rate_plan(uint32_t hz,uint32_t reserve_ms,
                                   struct dotr_sfx_ring_rate *out) {
    if(!hz || hz>48000 || !out) return false;
    uint32_t word=calc_aica_pitch(hz);
    unsigned octave=(word>>11)&15;
    unsigned mantissa=1024+(word&1023);
    unsigned step=octave&8 ? mantissa>>(16-octave) : mantissa<<octave;
    if(!step) return false;
    uint32_t bound=(11200*step+254)/255;
    uint64_t travel=dotr_sfx_ring_travel(bound,reserve_ms);
    uint32_t frames=travel<DOTR_SFX_LOW_RING/2 ? DOTR_SFX_LOW_RING : DOTR_SFX_HIGH_RING;
    if(travel>=frames/2) return false;
    *out=(struct dotr_sfx_ring_rate){hz,word,bound,frames};
    return true;
}

#endif
