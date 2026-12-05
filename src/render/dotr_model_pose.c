#ifdef DOTR_DREAMCAST
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#include "dreamcast/matrix_math.h"
#include "dreamcast/model_normal.h"
#include "dreamcast/model_pose.h"

extern void RhGeom_GetRotXYZMatrix(void *out, void *angles);
extern int func_001A22C0(float value);

_Static_assert(sizeof(dotr_model_pose_node_t) == 44, "Compact skeleton node");

static int sample_node(const dotr_model_pose_node_t *node, size_t index,
                       const dotr_model_pose_motion_t *motion, uint32_t pulse,
                       float translation[3], int rotation[3], float scale[3])
{
    __builtin_memcpy(translation, node->translation, sizeof(node->translation));
    __builtin_memcpy(rotation, node->rotation, sizeof(node->rotation));
    __builtin_memcpy(scale, node->scale, sizeof(node->scale));
    int flags = node->flags;
    const float factor = index ? motion->translation_factor : 1.0f;
    if (motion->kind != DOTR_MODEL_REST && index < motion->track_count[0]) {
        const dotr_model_motion_tracks_t *first = &motion->tracks[0][index];
        switch (motion->kind) {
        case DOTR_MODEL_FLOAT:
            flags = dotr_model_motion_float(first, motion->time[0], flags, translation, rotation, scale, factor);
            break;
        case DOTR_MODEL_PULSE:
            flags = dotr_model_motion_pulse(first, pulse, flags, translation, rotation, scale, factor);
            break;
        case DOTR_MODEL_BLEND:
            if (index < motion->track_count[1])
                flags = dotr_model_motion_blend(first, motion->time[0], motion->weight[0],
                                                &motion->tracks[1][index], motion->time[1],
                                                motion->weight[1], flags, translation, rotation, scale, factor);
            break;
        case DOTR_MODEL_REST:
            break;
        }
    }
    if (index == 0)
        __builtin_memcpy(scale, node->scale, sizeof(node->scale));
    return flags;
}

static int build_pose(dotr_model_pose_t *out, const dotr_model_pose_node_t *nodes,
                      size_t count, const float object_to_view[16],
                      const dotr_model_pose_motion_t *motion, float root_translation[3],
                      const float *view_to_screen)
{
    if (count == 0 || (unsigned)motion->kind > DOTR_MODEL_BLEND)
        return 0;
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].parent < -1 || (nodes[i].parent >= 0 && (size_t)nodes[i].parent >= i))
            return 0;

    dotr_model_pose_t root = {.cumulative_scale = {1.0f, 1.0f, 1.0f}};
    if (view_to_screen)
        dotr_multiply(root.position_basis, view_to_screen, object_to_view);
    else
        __builtin_memcpy(root.position_basis, object_to_view, sizeof(root.position_basis));
    float root_normal[12];
    dotr_model_root_normal_basis(root_normal, object_to_view);
    for (int c = 0; c < 3; ++c)
        __builtin_memcpy(root.normal_basis[c], &root_normal[4*c], sizeof(root.normal_basis[c]));

    const uint32_t pulse = motion->kind == DOTR_MODEL_PULSE ? func_001A22C0(motion->time[0]) : 0;
    for (size_t i = 0; i < count; ++i) {
        const dotr_model_pose_node_t *node = &nodes[i];
        const dotr_model_pose_t *parent = node->parent < 0 ? &root : &out[node->parent];
        dotr_model_pose_t *pose = &out[i];
        float translation[4], scale[3];
        int rotation[3];
        const int flags = sample_node(node, i, motion, pulse, translation, rotation, scale);
        if (i == 0 && root_translation)
            __builtin_memcpy(root_translation, translation, sizeof(node->translation));
        *pose = *parent;
        if (!(flags & 1)) {
            for (int lane = 0; lane < 3; ++lane)
                translation[lane] *= parent->cumulative_scale[lane];
            translation[3] = 1.0f;
            dotr_transform(parent->position_basis, translation, &pose->position_basis[12]);
        }
        if (!(flags & 2)) {
            float matrix[16];
            RhGeom_GetRotXYZMatrix(matrix, rotation);
            for (int c = 0; c < 3; ++c) {
                const float *col = &matrix[4*c];
                dotr_transform(parent->position_basis, col, &pose->position_basis[4*c]);
                for (int r = 0; r < 3; ++r)
                    pose->normal_basis[c][r] = (parent->normal_basis[0][r] * col[0] +
                                                parent->normal_basis[1][r] * col[1]) +
                                                parent->normal_basis[2][r] * col[2] + 0.0f;
            }
        }
        if (!(flags & 4))
            for (int lane = 0; lane < 3; ++lane)
                pose->cumulative_scale[lane] *= scale[lane];
    }
    return 1;
}

int dotr_model_pose_build(dotr_model_pose_t *out, const dotr_model_pose_node_t *nodes,
                          size_t count, const float object_to_view[16],
                          const dotr_model_pose_motion_t *motion, float root_translation[3])
{
    return build_pose(out, nodes, count, object_to_view, motion, root_translation, 0);
}

int dotr_model_pose_build_fast(dotr_model_pose_t *out, const dotr_model_pose_node_t *nodes,
                              size_t count, const float object_to_view[16],
                              const float view_to_screen[16])
{
    const dotr_model_pose_motion_t rest = {.kind = DOTR_MODEL_REST};
    return build_pose(out, nodes, count, object_to_view, &rest, 0, view_to_screen);
}

void dotr_model_pose_position(const dotr_model_pose_t *pose, float *position)
{
    const float *s = pose->cumulative_scale;
    /* Keep the ordered zero terms from the general matrix product.
     * Stage all results so position can overlap the input pose. */
    const float *m = pose->position_basis;
    float result[16];
    for (int r = 0; r < 4; ++r) {
        const float a = m[r], b = m[4+r], c = m[8+r], d = m[12+r];
        const float az = a * 0.0f, bz = b * 0.0f, cz = c * 0.0f, dz = d * 0.0f;
        result[r] = ((a * s[0] + bz) + cz) + dz;
        result[4+r] = ((az + b * s[1]) + cz) + dz;
        result[8+r] = ((az + bz) + c * s[2]) + dz;
        result[12+r] = ((az + bz) + cz) + d;
    }
    __builtin_memcpy(position, result, sizeof(result));
}

void dotr_model_pose_joint(const dotr_model_pose_t *pose, float position[4][4],
                           float normal_view[3][3])
{
    dotr_model_pose_position(pose, &position[0][0]);
    __builtin_memcpy(normal_view, pose->normal_basis, sizeof(pose->normal_basis));
}

void dotr_model_project_palette(void *records, size_t count, const float view_to_screen[16])
{
    unsigned char *record = records;
    for (size_t i = 0; i < count; ++i, record += 112)
        dotr_multiply(record, view_to_screen, record);
}

int dotr_model_pose_volume(const dotr_model_pose_t *pose, const dotr_model_pose_node_t *nodes,
                           const dotr_model_node_sphere_t *bounds, size_t count,
                           const dotr_model_volume_t *volume, float translation_factor)
{
    int flags = 0;
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].flags & 0x8000)
            continue;
        float transform[16], view_center[4];
        __builtin_memcpy(transform, pose[i].position_basis, sizeof(transform));
        const float *s = pose[i].cumulative_scale;
        float largest = s[0];
        if (largest < s[1])
            largest = s[1];
        if (largest < s[2])
            largest = s[2];
        const float radius = bounds[i].radius * (translation_factor * largest);
        const float local[] = {bounds[i].center[0], bounds[i].center[1], bounds[i].center[2], 1.0f};
        for (int c = 0; c < 3; ++c)
            for (int r = 0; r < 4; ++r)
                transform[4*c+r] *= s[c];
        dotr_transform(transform, local, view_center);
        flags |= dotr_model_volume_sphere(volume, view_center, radius);
    }
    return flags;
}
#endif
