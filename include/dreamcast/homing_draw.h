#ifndef DOTR_HOMING_DRAW_H
#define DOTR_HOMING_DRAW_H
#include <stdint.h>
#include "effect_billboard.h"

enum dotr_homing_material {
    DOTR_HOMING_HIT7, DOTR_HOMING_BURST0, DOTR_HOMING_FLAME15_ADD,
    DOTR_HOMING_FLAME15_SUB, DOTR_HOMING_RADIAL1, DOTR_HOMING_RADIAL13,
    DOTR_HOMING_NUMBER15, DOTR_HOMING_TRAIL, DOTR_HOMING_MATERIAL_COUNT
};
typedef struct {
    dotr_billboard_corner_t point[4];
    int16_t u0, v0, u1, v1; /* authored texel endpoints, before cropped-view remap */
    uint8_t r, g, b, alpha[4];
} dotr_homing_quad_t;

/* Synchronous borrow. A trail is one outer key-zero insertion; its
 * interior quads remain in emission order, not reverse key-zero order. */
void dotr_practice_homing_quad(unsigned material, unsigned key, const dotr_homing_quad_t *quad);
void dotr_practice_homing_trail_group(int begin);
#endif
