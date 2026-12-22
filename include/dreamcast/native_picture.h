#ifndef DOTR_NATIVE_PICTURE_H
#define DOTR_NATIVE_PICTURE_H

#include <stdint.h>

typedef struct {
    uint16_t row, extent;
    int16_t left, top;
    uint32_t depth;
    uint8_t reveal;
} dotr_native_picture_t;

/* Collect the authored picture layer. Read the current game state once, before
 * acquiring Storage leases. A zero-area picture produces no sampled pixels. */
int dotr_native_reincarnation_pictures(int left, int top, dotr_native_picture_t out[3]);

#endif
