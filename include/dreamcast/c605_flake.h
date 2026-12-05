#ifndef DOTR_C605_FLAKE_H
#define DOTR_C605_FLAKE_H

#include <stdint.h>

typedef struct {
    uint16_t left, top, right, bottom;
    uint8_t cell, gain;
} dotr_c605_flake_t;

typedef struct {
    uint16_t x[4], y[4];
    uint16_t u, v;
    uint8_t gain;
} dotr_c605_flame_t;

void dotr_practice_c605_flake(const dotr_c605_flake_t *flake);
void dotr_practice_c605_flame(const dotr_c605_flame_t *flame);

#endif
