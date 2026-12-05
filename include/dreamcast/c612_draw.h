#ifndef DOTR_C612_DRAW_H
#define DOTR_C612_DRAW_H

#include <stdint.h>

enum dotr_c612_kind {
    DOTR_C612_WAVE,
    DOTR_C612_FLAME_DARK,
    DOTR_C612_FLAME_LIGHT,
    DOTR_C612_KINDS,
};

typedef struct {
    uint16_t x[4], y[4];
    float w[4];
    uint32_t order;
    uint8_t gain, cell;
} dotr_c612_sprite_t;

void dotr_practice_c612_sprite(enum dotr_c612_kind kind, const dotr_c612_sprite_t *draw);

#endif
