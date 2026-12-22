#ifndef DOTR_C513_DRAW_H
#define DOTR_C513_DRAW_H

#include <stdint.h>

enum dotr_c513_material {
    DOTR_C513_SPARK,
    DOTR_C513_RING,
    DOTR_C513_RADIAL0,
    DOTR_C513_RADIAL1,
    DOTR_C513_ROTATED, DOTR_C514_CREST, DOTR_BOARD_CELL0, DOTR_BOARD_CELL1,
};

typedef struct {
    uint16_t x[4], y[4];
    float view_w[4];
    uint32_t order_key;
    uint8_t gain;
} dotr_c513_quad_t;

/* Emits one accepted quad, in source TL/TR/BL/BR order. Ring corners
 * use the source's inner/outer pair order. NULL refuses the draw. */
void dotr_practice_c513_quad(enum dotr_c513_material material, const dotr_c513_quad_t *quad);

/* Nine authored points, four additive foreground sectors, no GS packet. */
void dotr_practice_c514_fan(const void *center, const void *outline, const void *view, unsigned gain);

void dotr_practice_board_fan(const void *center, const void *outline, const void *view,
                             unsigned gain, unsigned cell);
#endif
