#include "model_palette.h"
#include "dreamcast/matrix_math.h"
#include <sh4zam/shz_vector.h>

static bool palette_indices_fit(const dotr_model_pose_node_t *nodes, size_t count,
                                size_t joint_count)
{
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].joint != 0 && nodes[i].joint >= joint_count)
            return false;
    return true;
}

/* Projection is disjoint from joint storage. Transform from scaled pose
 * straight into each destination column, with the original add order. */
static void prepare_position(const dotr_model_pose_t *pose, float out[4][4], const float *projection)
{
    if (!projection) {
        dotr_model_pose_position(pose, &out[0][0]);
        return;
    }
    float position[16];
    dotr_model_pose_position(pose, position);
    for (int c = 0; c < 4; ++c)
        dotr_transform(projection, position + 4*c, out[c]);
}

bool dotr_model_prepare_palette(dotr_model_joint_t *joint, dotr_model_point_joint_t *point_joint,
                                 size_t joint_count, const dotr_model_pose_t *pose,
                                 const dotr_model_pose_node_t *nodes, size_t count,
                                 const float rgb_from_view[3][3], const float *postprojection)
{
    if ((joint == NULL) == (point_joint == NULL) || (point_joint && postprojection) ||
        !palette_indices_fit(nodes, count, joint_count))
        return false;

    const shz_vec3_t lighting_x = shz_vec3_init(rgb_from_view[0][0], rgb_from_view[0][1], rgb_from_view[0][2]);
    const shz_vec3_t lighting_y = shz_vec3_init(rgb_from_view[1][0], rgb_from_view[1][1], rgb_from_view[1][2]);
    const shz_vec3_t lighting_z = shz_vec3_init(rgb_from_view[2][0], rgb_from_view[2][1], rgb_from_view[2][2]);
    for (size_t i = 0; i < count; ++i) {
        const uint16_t index = nodes[i].joint;
        if (!index)
            continue;
        dotr_model_joint_t *out = point_joint ? &point_joint[index].joint : &joint[index];
        const float (*normal)[3] = pose[i].normal_basis;
        prepare_position(&pose[i], out->position, postprojection);
        if (point_joint)
            __builtin_memcpy(point_joint[index].normal_view, normal, sizeof(pose[i].normal_basis));
        for (int c = 0; c < 3; ++c) {
            shz_vec3_t rgb = shz_vec3_add(shz_vec3_scale(lighting_x, normal[c][0]),
                                        shz_vec3_scale(lighting_y, normal[c][1]));
            rgb = shz_vec3_add(rgb, shz_vec3_scale(lighting_z, normal[c][2]));
            out->normal_rgb[c][0] = rgb.x;
            out->normal_rgb[c][1] = rgb.y;
            out->normal_rgb[c][2] = rgb.z;
        }
    }
    return true;
}

bool dotr_model_prepare_alpha_palette(float (*positions)[16], size_t joint_count,
                                       const dotr_model_pose_t *pose,
                                       const dotr_model_pose_node_t *nodes, size_t count,
                                       const float view_to_screen[16])
{
    if (!palette_indices_fit(nodes, count, joint_count))
        return false;

    for (size_t i = 0; i < count; ++i) {
        const uint16_t index = nodes[i].joint;
        if (!index)
            continue;
        prepare_position(&pose[i], (float (*)[4])positions[index], view_to_screen);
    }
    return true;
}
