#ifndef DOTR_C400_DRAW_H
#define DOTR_C400_DRAW_H

#include <stdint.h>

typedef struct {
    int16_t x[4], y[4];
    uint8_t cell, brightness, opacity;
} dotr_c400_quad_t;

/* The fixed member calls this during its original synchronous effect
 * draw. The resident implementation copies the borrowed stack input. */
void dotr_campaign_c400_append_quad(const dotr_c400_quad_t *quad);

#endif
