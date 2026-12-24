#include "model_draw_bounds.h"
#include "dreamcast/matrix_math.h"
#include <sh4zam/shz_scalar.h>
#include <sh4zam/shz_vector.h>

static inline float dot3(const float *a, const float *b) {
    return shz_vec3_dot(shz_vec3_init(a[0],a[1],a[2]), shz_vec3_init(b[0],b[1],b[2]));
}

/* Bound the largest stretch using the maximum absolute row sum of M^T M.
 * The game transforms sphere centers but applies node radii independently. */
static float idle_scale(const float *m) {
    const float *x = m, *y = m+4, *z = m+8;
    const float xy = shz_fabsf(dot3(x, y));
    const float xz = shz_fabsf(dot3(x, z));
    const float yz = shz_fabsf(dot3(y, z));
    float bound = dot3(x, x) + xy + xz;
    const float row_y = xy + dot3(y, y) + yz;
    const float row_z = xz + yz + dot3(z, z);
    if (row_y > bound) bound = row_y;
    if (row_z > bound) bound = row_z;
    return bound > 1.f ? shz_sqrtf(bound) : 1.f;
}

bool dotr_model_prepare_draw_bounds(dotr_model_draw_bounds_t *out,
                                    const dotr_model_bound_inputs_t *inputs,
                                    dotr_model_pose_t *pose, size_t pose_capacity,
                                    const dotr_model_pose_node_t *nodes,
                                    const dotr_model_node_sphere_t *node_bounds, size_t count,
                                    const dotr_model_pose_motion_t *motion)
{
    const dotr_model_placement_t *placed = inputs->placement;
    const float root_local[4] = {placed->root_center[0], placed->root_center[1],
                                 placed->root_center[2], 1.0f};
    float root_view[4];
    dotr_transform(inputs->object_to_view, root_local, root_view);

    dotr_model_draw_bounds_t result;
    if (inputs->previous_world_center) {
        dotr_transform(inputs->world_to_view, inputs->previous_world_center, result.sample_view_center);
    } else {
        __builtin_memcpy(result.sample_view_center, root_view, sizeof(root_view));
    }
    result.point_in_range = inputs->point &&
        dotr_model_point_light_in_range(inputs->point, result.sample_view_center, placed->root_radius);

    if (motion->kind == DOTR_MODEL_REST) {
        result.volume_flags = dotr_model_volume_sphere(inputs->volume, root_view, placed->root_radius);
        result.route = dotr_model_volume_route(result.volume_flags, inputs->has_alpha, result.point_in_range);
    } else {
        if (count == 0 || count > pose_capacity || !node_bounds)
            return false;
        if (inputs->idle_reach) {
            const float *m = inputs->object_to_view;
            const int flags = dotr_model_volume_sphere(inputs->volume, m+12, inputs->idle_reach * idle_scale(m));
            if (!(flags & DOTR_MODEL_VOLUME_VISIBLE) || flags == DOTR_MODEL_VOLUME_VISIBLE) {
                const size_t required = (flags & DOTR_MODEL_VOLUME_VISIBLE) ? count :
                    inputs->coordinate_nodes(inputs->slot, count);
                if (required && !dotr_model_pose_build(pose, nodes, required, m, motion, NULL))
                    return false;
                result.volume_flags = flags;
                result.route = DOTR_MODEL_NORMAL;
                *out = result;
                return true;
            }
        }
        if (!dotr_model_pose_build(pose, nodes, count, inputs->object_to_view, motion, NULL))
            return false;

        dotr_model_node_sphere_t root_bounds = node_bounds[0];
        root_bounds.radius = placed->root_radius;
        const float factor = motion->translation_factor;
        result.volume_flags = dotr_model_pose_volume(pose, nodes, &root_bounds, 1, inputs->volume, factor);
        if (count > 1)
            result.volume_flags |= dotr_model_pose_volume(pose + 1, nodes + 1, node_bounds + 1,
                                                        count - 1, inputs->volume, factor);
        result.route = DOTR_MODEL_NORMAL;
    }
    *out = result;
    return true;
}
