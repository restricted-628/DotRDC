#ifndef DOTR_MODEL_ALPHA_H
#define DOTR_MODEL_ALPHA_H

#include <stdint.h>

typedef struct {
    float far_depth, fog_offset, fog_slope;
    float gs_origin_x, gs_origin_y;
} dotr_model_alpha_view_t;

typedef struct {
    uint16_t xy[2];
    uint32_t depth;
    uint8_t fog;
    float s, t, q;
} dotr_model_alpha_vertex_t;

/* Divide homogeneous XYZ in place and preserve W. GS origin is added
 * for the authored XY guard and fixed-point conversion if the caller's
 * matrix removed it. UVs are the original signed 12-bit-fraction values.
 * Refusal preserves the vertex result and still produces divided XYZ/W. */
int dotr_model_alpha_finish(dotr_model_alpha_vertex_t *out, const dotr_model_alpha_view_t *view,
                             float projected[4], int raw_u, int raw_v);

#endif
