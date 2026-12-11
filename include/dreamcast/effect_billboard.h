#ifndef DOTR_EFFECT_BILLBOARD_H
#define DOTR_EFFECT_BILLBOARD_H
#include <stdint.h>

/* TL, TR, BL, BR in source order. Offset construction is shared across
 * particles of one emitter, but positions and perspective W are not. */
typedef struct { float x[4], y[4]; } dotr_billboard_shape_t;
typedef struct { uint16_t x, y; uint32_t depth; float w; } dotr_billboard_corner_t;
enum dotr_billboard_rotation { DOTR_BB_AXIS, DOTR_BB_RECTANGLE, DOTR_BB_RADIAL };
enum dotr_billboard_aspect { DOTR_BB_FIT, DOTR_BB_SCALE_Y, DOTR_BB_EMITTER_ST };
void dotr_billboard_shape(dotr_billboard_shape_t *out, float width, float height,
                          float size, int angle, enum dotr_billboard_rotation rotation,
                          enum dotr_billboard_aspect aspect);
unsigned dotr_billboard_project(const dotr_billboard_shape_t *shape, float x, float y, float z,
                                const void *matrix, dotr_billboard_corner_t corners[4]);
#endif
