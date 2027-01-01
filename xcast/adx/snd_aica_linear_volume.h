#ifndef SND_AICA_LINEAR_VOLUME_H
#define SND_AICA_LINEAR_VOLUME_H

#include <stdint.h>

static inline uint8_t snd_aica_linear_to_tl(uint8_t volume) {
    static const uint8_t tl[256] = {
#include "aica-linear-levels.inc"
    };
    return tl[volume];
}

#endif
