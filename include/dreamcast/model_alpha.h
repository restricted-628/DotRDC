#ifndef DOTR_MODEL_ALPHA_H
#define DOTR_MODEL_ALPHA_H

#include <stdint.h>
#include "dreamcast/model_material.h"
#include "dreamcast/model_view.h"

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

/* Match the authored CPU fog offset order. Origin is zero for the original
 * GS-space matrix and is added only if the retained projection removed it. */
dotr_model_alpha_view_t dotr_model_alpha_view(float far_depth, float fog_near,
                                               float fog_far, int with_fog,
                                               float origin_x, float origin_y);

/* The CPU draw reads the applied RhView's base depth fog even when
 * SzView selected an override for the opaque method. Its palette uses
 * raw GS coordinates, so the viewport origin stays zero here. */
dotr_model_alpha_view_t dotr_model_alpha_from_view(const dotr_model_view_t *view, int depth_fog);

/* Accumulate one Compact influence in authored order. Both the input point
 * and the result are homogeneous four-float records. */
void dotr_model_alpha_accumulate(float sum[4], const float position[4],
                                  const float local_to_screen[16], uint16_t weight);

/* Pack the CPU fallback color from the already adjusted RH0 material. */
uint32_t dotr_model_alpha_color(const dotr_model_material_record_t *material);

/* Divide homogeneous XYZ in place and preserve W. GS origin is added
 * for the authored XY guard and fixed-point conversion if the caller's
 * matrix removed it. UVs are the original signed 12-bit-fraction values.
 * Refusal preserves the vertex result and still produces divided XYZ/W. */
int dotr_model_alpha_finish(dotr_model_alpha_vertex_t *out, const dotr_model_alpha_view_t *view,
                             float projected[4], int raw_u, int raw_v);

#endif
