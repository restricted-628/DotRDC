#ifndef DOTR_MODEL_POSE_H
#define DOTR_MODEL_POSE_H

#include <stddef.h>
#include "dreamcast/model_motion.h"
#include "dreamcast/model_volume.h"

/* Prepared Compact skeleton record. Parents precede children in the
 * original traversal order. Joint zero marks a node with no exported joint. */
typedef struct {
    int parent;
    uint16_t flags, joint;
    float scale[3];
    int rotation[3];
    float translation[3];
} dotr_model_pose_node_t;

typedef enum {
    DOTR_MODEL_REST,
    DOTR_MODEL_FLOAT,
    DOTR_MODEL_PULSE,
    DOTR_MODEL_BLEND,
} dotr_model_motion_kind_t;

typedef struct {
    dotr_model_motion_kind_t kind;
    const dotr_model_motion_tracks_t *tracks[2];
    size_t track_count[2];
    float time[2], weight[2], translation_factor;
} dotr_model_pose_motion_t;

typedef struct {
    float position_basis[16];
    float normal_basis[3][3];
    float cumulative_scale[3];
} dotr_model_pose_t;

typedef struct {
    float center[3], radius;
} dotr_model_node_sphere_t;

/* Caller owns one pose record per source node. Supply the view and object
 * placement already composed. Position/normal columns stay separate and
 * the optional root capture is before parent-scale multiplication. */
int dotr_model_pose_build(dotr_model_pose_t *out, const dotr_model_pose_node_t *nodes,
                          size_t count, const float object_to_view[16],
                          const dotr_model_pose_motion_t *motion, float root_translation[3]);

/* The static fast draw composes projection before the hierarchy. The normal
 * columns are still seeded from the unprojected root. Use the view-space
 * root sphere to choose this route before building its screen-space pose. */
int dotr_model_pose_build_fast(dotr_model_pose_t *out, const dotr_model_pose_node_t *nodes,
                              size_t count, const float object_to_view[16],
                              const float view_to_screen[16]);

/* Materialize an exported joint for the selected vertex method. The
 * unscaled position basis is available separately for coordinate bookings. */
void dotr_model_pose_position(const dotr_model_pose_t *pose, float *position);
void dotr_model_pose_joint(const dotr_model_pose_t *pose, float position[4][4],
                           float normal_view[3][3]);

/* Publish a normal view-space pose to the current draw owner's existing
 * coordinate bookings. Call once after booking and before GetAnyCoordinate
 * or changing views. IDs index original traversal records, including
 * nodes with no exported joint. The recorded basis excludes node scale. */
void dotr_rhmodel_publish_pose_coordinates(const dotr_model_pose_t *pose, size_t count);

/* In-place preprojection for the original seven-column palette layout.
 * Only the 64-byte position portion of each 112-byte record changes. */
void dotr_model_project_palette(void *records, size_t count, const float view_to_screen[16]);

/* Combine the authored active-node sphere flags for animated normal draws.
 * Bounds follow the source traversal order. Use the placed model radius for
 * the first node when the game emitter has overridden its authored radius. */
int dotr_model_pose_volume(const dotr_model_pose_t *pose, const dotr_model_pose_node_t *nodes,
                           const dotr_model_node_sphere_t *bounds, size_t count,
                           const dotr_model_volume_t *volume, float translation_factor);

#endif
