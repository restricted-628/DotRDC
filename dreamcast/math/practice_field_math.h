#ifndef DOTR_PRACTICE_FIELD_MATH_H
#define DOTR_PRACTICE_FIELD_MATH_H

#include "dreamcast/practice_camera_state.h"
#include "dreamcast/practice_light_state.h"
#include "model_vertex.h"
#include <dc/pvr_frustum.h>

typedef struct {
    pvr_frustum_t frustum;
    matrix_t world_to_view;
    matrix_t view_to_screen;
    dotr_model_clip_t strip_clip;
    float screen_to_world_y[4];
} dotr_practice_field_camera_t;

typedef struct {
    float rgb_from_view[3][3];
    dotr_model_fog_t fog;
} dotr_practice_field_lighting_t;

/* Capture after the caller successfully applies game view 0 and before it
 * visits models or another view. Refresh on each authored camera update.
 * Outputs remain unchanged when either camera operation returns false. */
bool dotr_practice_field_camera_capture(dotr_practice_field_camera_t *out);
bool dotr_practice_field_camera_prepare(dotr_practice_field_camera_t *out,
                                       const dotr_practice_camera_state_t *state);

/* Prepare directional RGB and active fog pairs from the captured game state.
 * An active fog pair must have a finite, nonzero span. The caller retains
 * fog_rgba and the point-light eligibility inputs in the snapshot. */
bool dotr_practice_field_prepare_lighting(dotr_practice_field_lighting_t *out,
                                         const dotr_practice_field_camera_t *camera,
                                         const dotr_practice_light_state_t *light);

/* Use the authored method and the selected depth/height fog coefficients.
 * The method and joint must use the same clipped setting. */
void dotr_practice_field_prepare_method(dotr_model_nonpoint_t *out,
                                       const dotr_practice_field_camera_t *camera,
                                       bool clipped, bool height_fog, dotr_model_fog_t fog);

/* Position maps raw Compact XYZ through its authored pose. The normal basis
 * is separately posed in view space and includes the source short scale
 * (1/32760). RGB columns map view-space normals to directional intensity.
 * Inputs are finite and initialized, and all typed objects are disjoint. */
void dotr_practice_field_prepare_joint(dotr_model_joint_t *out,
                                      const dotr_practice_field_camera_t *camera,
                                      const matrix_t *local_to_world,
                                      const float normal_to_view[3][3],
                                      const float rgb_from_view[3][3],
                                      bool clipped);

#endif
