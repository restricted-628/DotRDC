#ifndef DOTR_C500_STRIP_H
#define DOTR_C500_STRIP_H

#include <stdint.h>

typedef struct {
    uint16_t x, y;
    uint32_t gs_z;
    float raw_w;
} dotr_c500_strip_corner_t;

typedef struct {
    dotr_c500_strip_corner_t corners[4];
    uint32_t order;
    unsigned cell;
} dotr_c500_strip_quad_t;

/* Copies the admitted corners during the member invocation. A null
 * input means the member encountered an unsupported material state. */
void dotr_practice_c500_strip_quad(const dotr_c500_strip_quad_t *quad);

#endif
