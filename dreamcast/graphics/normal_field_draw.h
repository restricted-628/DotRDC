#ifndef DOTR_NORMAL_FIELD_DRAW_H
#define DOTR_NORMAL_FIELD_DRAW_H

#include "practice_meadow.h"
#include "retained_field.h"
#include "dreamcast/model_pose.h"
#include "dreamcast/model_draw_inputs.h"

/* The scene owner holds the Normal PCC1, pose/skeleton, prepared per-strip
 * headers and sampled texture through capture and bank retirement. The
 * authenticated source metadata supplies root-center and clip membership. */
typedef struct {
    const dotr_retained_field_mesh_t *mesh;
    const dotr_meadow_pose_t *pose;
    const dotr_model_pose_node_t *root;
    const pvr_poly_hdr_t *const *materials;
    const dotr_retained_draw_source_t *source;
} dotr_normal_field_draw_t;

/* Capture the game-owned view already applied by Main_Draw, and slot 81's
 * current pose, light and fog. The projection scratch has 89 entries.
 * The scene owner composes the other visible layers and installs fog_rgba
 * when using these packets. An empty append, including a suppressed draw,
 * leaves the destination extent and fog color unchanged. */
int dotr_normal_field_capture_live(const dotr_normal_field_draw_t *field,
                                   dotr_model_vertex_t *projected, bool *visible,
                                   void *output, size_t capacity, size_t *written,
                                   uint8_t fog_rgba[4]);

#endif
