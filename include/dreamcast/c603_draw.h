#ifndef DOTR_C603_DRAW_H
#define DOTR_C603_DRAW_H

#include <stdint.h>

enum { DOTR_C603_COLUMNS = 16, DOTR_C603_ROWS = 23 };

typedef struct {
    uint16_t x[4], y[4];
    float view_w[4];
    uint32_t order;
    uint16_t u, v;
    uint8_t gain;
} dotr_c603_quad_t;

void dotr_practice_c603_card(const void *source, const void *node, unsigned erase);
void dotr_practice_c603_quad(const dotr_c603_quad_t *quad);

/* Alternate card: 8x8 cells on a 256x368 canvas, emitted in row order.
 * The view and tile are borrowed only until this call returns. */
typedef struct {
    float x, y, z, half;
    uint16_t u, v;
    uint8_t gain;
} dotr_c603_tile8_t;
void dotr_practice_c603_tile8(const float *view, const dotr_c603_tile8_t *tile);

#endif
