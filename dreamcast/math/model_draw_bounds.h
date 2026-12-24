#ifndef DOTR_MODEL_DRAW_BOUNDS_H
#define DOTR_MODEL_DRAW_BOUNDS_H

#include "dreamcast/model_placement.h"
#include "dreamcast/model_pose.h"
#include "model_vertex.h"

typedef struct {
    const float *object_to_view;
    const float *world_to_view;
    const dotr_model_placement_t *placement;
    const dotr_model_volume_t *volume;
    const dotr_model_point_light_t *point;
    const float *previous_world_center;
    bool has_alpha;
    /* Nonzero only for a cooked board idle. On rejection only the prefix
     * needed by the coordinate publisher is valid. */
    unsigned slot;
    uint16_t idle_reach; /* Matches the cooked board radius and its owner. */
    size_t (*coordinate_nodes)(int, size_t);
} dotr_model_bound_inputs_t;

typedef struct {
    float sample_view_center[4];
    dotr_model_route_t route;
    int volume_flags;
    bool point_in_range;
} dotr_model_draw_bounds_t;

/* Derive the static route from the placed root sphere. For animation,
 * evaluate a normal view-space pose once, then combine its original
 * node bounds. Reuse that pose for the retained vertex and alpha paths.
 * Supply one pose and one original node sphere per node for animation.
 * The placement already includes the game's override of the root sphere.
 * Point range and depth may use a booked previous world center. */
bool dotr_model_prepare_draw_bounds(dotr_model_draw_bounds_t *out,
                                    const dotr_model_bound_inputs_t *inputs,
                                    dotr_model_pose_t *pose, size_t pose_capacity,
                                    const dotr_model_pose_node_t *nodes,
                                    const dotr_model_node_sphere_t *node_bounds, size_t count,
                                    const dotr_model_pose_motion_t *motion);

#endif
