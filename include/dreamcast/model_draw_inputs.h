#ifndef DOTR_MODEL_DRAW_INPUTS_H
#define DOTR_MODEL_DRAW_INPUTS_H

#include "dreamcast/practice_light_state.h"
#include <stdbool.h>

typedef struct {
    dotr_practice_light_state_t light;
    float material_gain[2];
    float previous_world_center[4];
    bool has_previous_center;
} dotr_model_draw_lighting_t;

/* Read the light set and material coefficients from the admitted game
 * slot after applying the camera or running a pre-model callback. The
 * light settings always belong to SzView 0, including pushed RhViews.
 * The optional center is the original coordinate-booking result from
 * the previous draw. Transform it by the applied view for point range
 * and sample depth. Static culling still uses the current root sphere.
 * Capture before the draw clears the previous-center flag. */
int dotr_szmodel_capture_draw_lighting(int slot, dotr_model_draw_lighting_t *out);

#endif
