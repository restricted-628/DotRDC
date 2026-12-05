#ifndef DOTR_C605_FLAKE_H
#define DOTR_C605_FLAKE_H

#include <stdint.h>

typedef struct {
    uint16_t left, top, right, bottom;
    uint8_t cell, gain;
} dotr_c605_flake_t;

void dotr_practice_c605_flake(const dotr_c605_flake_t *flake);

#endif
