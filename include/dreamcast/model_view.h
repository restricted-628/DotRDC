#ifndef DOTR_MODEL_VIEW_H
#define DOTR_MODEL_VIEW_H

typedef struct {
    float world_to_view[4][4];
    float view_to_gs[4][4];
    float gs_to_world_y[4];
    float gs_origin_x, gs_origin_y;
    float width, height;
    float focal_distance, near_depth, far_depth;
} dotr_model_view_t;

/* Capture the active game view after its owner constructs the matrices.
 * Height fog uses the GS-space row on undivided coordinates. Convert XY
 * to the retained viewport after the divide. A singular inverse leaves
 * out unchanged. Capture once per applied camera. */
int dotr_rhview_capture_model_view(dotr_model_view_t *out);

#endif
