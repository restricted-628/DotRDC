#ifndef DOTR_MODEL_DRAW_INPUTS_H
#define DOTR_MODEL_DRAW_INPUTS_H

#include "dreamcast/practice_light_state.h"
#include "dreamcast/model_motion_state.h"
#include "dreamcast/model_trails.h"
#include "dreamcast/duel_unit_draw.h"
#include "dreamcast/model_placement.h"
#include <stdbool.h>

typedef struct {
    dotr_practice_light_state_t light;
    float material_gain[2];
    float previous_world_center[4];
    bool has_previous_center;
    /* The original no-header draw skips depth and color at this weight. */
    bool suppress_base_draw;
} dotr_model_draw_lighting_t;

/* Read the light set and material coefficients from the admitted game
 * slot after applying the camera or running a pre-model callback. The
 * light settings always belong to SzView 0, including pushed RhViews.
 * The optional center is the original coordinate-booking result from
 * the previous draw. Transform it by the applied view for point range
 * and sample depth. Static culling still uses the current root sphere.
 * Capture before the draw clears the previous-center flag. */
int dotr_szmodel_capture_draw_lighting(int slot, dotr_model_draw_lighting_t *out);

/* Install the original root center, radius and radius-derived scale for
 * an admitted retained body with no legacy backing. The scene owner
 * supplies the verified sphere and owns all readiness and lifetime flags. */
int dotr_szmodel_publish_retained_bounds(int slot, const dotr_model_node_sphere_t *root);

typedef struct {
    float root_center[3];
    /* Node 1 translation divided by the source model's translation factor.
     * NULL selects the original default pivot. */
    const float *center_offset;
    unsigned char motion_mask;
} dotr_retained_draw_source_t;

typedef struct {
    dotr_model_placement_t placement;
    dotr_model_draw_lighting_t lighting;
    dotr_model_motion_state_t motion;
} dotr_retained_draw_inputs_t;

/* The owner has verified the scene slot, published the usual radius/scale
 * and motion state, applied its camera, and holds the current asset lease.
 * Capture an ordinary draw without consulting the legacy RH0 or MOT pointers.
 * The motion mask names the clips available for that same asset generation.
 * The output and source storage must be disjoint. */
int dotr_szmodel_capture_retained_draw(int slot, dotr_retained_draw_inputs_t *out,
                                       const dotr_retained_draw_source_t *source);

/* Stage scenery may multiply the local axes before radius and pivot setup.
 * The live slot and the actor's motion clock must not be changed. */
int dotr_szmodel_capture_scaled_draw(int slot, dotr_retained_draw_inputs_t *out,
                                    const dotr_retained_draw_source_t *source,
                                    const float scale[3]);

/* The texture pass is independent of the ordinary draw's composite alpha.
 * Capture without altering the slot's matrix-update or history flags. */
int dotr_szmodel_capture_retained_shot(int slot, dotr_retained_draw_inputs_t *out,
                                       const dotr_retained_draw_source_t *source);

/* The reflected pass replaces actor intensity when alpha differs from 128.
 * A non-null three-component intensity replaces all three slot coefficients. */
int dotr_szmodel_capture_reflection(int slot, dotr_retained_draw_inputs_t *out,
    const dotr_retained_draw_source_t *source, unsigned alpha, const float intensity[3]);

/* Resolve a saved trail against the held model's current bounds/lighting and
 * asset clip mask at its authored draw boundary. Never install the saved
 * pose in the live slot. Retain the resolved inputs/packets and the matching
 * model generation before letting the game advance or rebind this slot. */
int dotr_szmodel_capture_trail_inputs(const dotr_model_trail_t *pose,
                                     const dotr_retained_draw_source_t *source,
                                     dotr_retained_draw_inputs_t *out,
                                     dotr_duel_unit_filter_t *filter);

#endif
