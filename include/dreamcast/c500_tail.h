#ifndef DOTR_C500_TAIL_H
#define DOTR_C500_TAIL_H

#include "dreamcast/c500_strip.h"

typedef struct {
    dotr_c500_strip_corner_t corners[4];
    uint32_t order;
    uint8_t vertices;
    uint8_t r, g, b, gain[4];
} dotr_c500_tail_face_t;

/* Copies one accepted source face while the overlay holds its draw scope. */
void dotr_practice_c500_tail_face(const dotr_c500_tail_face_t *face);

#endif
