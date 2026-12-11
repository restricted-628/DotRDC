#ifndef DOTR_C557_DRAW_H
#define DOTR_C557_DRAW_H

#include <stdint.h>

enum dotr_c557_kind {
    DOTR_C557_RAIN,
    DOTR_C557_SPARK,
    DOTR_C557_FLAME_ADD,
    DOTR_C557_FLAME_SUB,
    DOTR_C557_FLAME_OVER,  /* 32px horizontal cells, fixed priority */
    DOTR_C557_KINDS,
};

typedef struct {
    uint16_t x[4], y[4];
    float w[4];
    uint32_t order;
    uint8_t r, g, b, gain, cell;
} dotr_c557_draw_t;

/* Copies each emission while the original member owns its scene state.
 * Rain emits the original two additive strokes with one capture call. */
void dotr_practice_c557_draw(enum dotr_c557_kind kind, const dotr_c557_draw_t *draw);

#endif
