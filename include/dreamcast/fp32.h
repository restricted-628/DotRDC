#ifndef DOTR_DC_FP32_H
#define DOTR_DC_FP32_H

/* GCC -m4-single can lower an unsigned word conversion through FPSCR.PR.
 * Keep the common path to signed FLOAT. For the upper half, shift the
 * discarded bit into the sticky bit, round once, then scale exactly. */
static inline float dotr_u32_float(unsigned value) {
    if (value <= 0x7fffffffu)
        return (float)(int)value;
    return (float)(int)((value >> 1) | (value & 1u)) * 2.0f;
}

#endif
