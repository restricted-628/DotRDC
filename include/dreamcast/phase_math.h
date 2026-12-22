#ifndef DOTR_PHASE_MATH_H
#define DOTR_PHASE_MATH_H

#include <sh4zam/shz_trig.h>

/* Caller bounds the angle to one turn. The high term of 2pi/65536
 * times any phase here is exact. Restore sub-step motion after FSCA.
 * Inline so a caller using just one component pays for one correction. */
static inline __attribute__((always_inline))
shz_sincos_t dotr_phase_pair(float radians) {
    const int phase = (int)(radians * (65536.0f / SHZ_F_TAU));
    if (!phase) return (shz_sincos_t){radians, 1.0f};
    const float tail = (radians - phase * 0x1.92p-14f) - phase * 2.953044402444812e-8f;
    const shz_sincos_t pair = shz_sincosu16((uint16_t)phase);
    return (shz_sincos_t){pair.sin + pair.cos * tail, pair.cos - pair.sin * tail};
}
#endif
