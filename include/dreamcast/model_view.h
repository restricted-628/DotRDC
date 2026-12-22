#ifndef DOTR_MODEL_VIEW_H
#define DOTR_MODEL_VIEW_H

#include "dreamcast/model_raster.h"
#include <stdint.h>

typedef struct {
    float world_to_view[4][4];
    /* Column-major viewport projection: (fx*x + cx*z, fy*y + cy*z, 1, z).
     * PVR depth is reciprocal W. A render-target offset is applied at emit. */
    float view_to_screen[4][4];
    float screen_to_world_y[4];
    float width, height;
    float focal_distance, near_depth, far_depth;
    dotr_model_fog_ranges_t base_fog;
    uint8_t base_fog_rgba[4];
    /* The inverse belongs to this capture. A HUD preview can apply another
     * camera and pop it without restoring the global inverse. */
    float view_to_world[16];
} dotr_model_view_t;

/* Capture the active game view after its owner constructs the matrices.
 * Height fog uses the inverse row on undivided viewport coordinates. A singular inverse leaves
 * out unchanged. Capture once per applied camera. base_fog is the
 * state sent on view application. Per-model SzView overrides and
 * RhModel fog flags still apply when preparing a draw. */
int dotr_rhview_capture_model_view(dotr_model_view_t *out);

#endif
