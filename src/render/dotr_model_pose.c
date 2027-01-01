#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#include "dreamcast/matrix_math.h"
#include "dreamcast/model_normal.h"
#include "dreamcast/model_pose.h"
#include "dreamcast/native_math.h"
#ifdef DOTR_DC_SHZ_GEOMETRY
#include <sh4zam/shz_matrix.h>
#include <sh4zam/shz_xmtrx.h>
#endif

extern void RhGeom_GetRotXYZMatrix(void *out, void *angles);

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

#ifdef DOTR_DC_SHZ_GEOMETRY
/* These float arrays may only be word-aligned. Keep the FTRV result
 * in registers instead of staging a vector copy on the stack. */
static inline __attribute__((always_inline)) void store_column(float *dst, shz_vec4_t v) {
    dst[0] = v.x;
    dst[1] = v.y;
    dst[2] = v.z;
    dst[3] = v.w;
}
#endif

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

#ifdef DOTR_DC_SHZ_GEOMETRY
    /* Validation is complete. Borrow XMTRX for the skeleton, with a
     * single restore after the last node. Motion sampling and rotation
     * generation finish before loading each parent's transform. */
    shz_mat4x4_t saved;
    shz_xmtrx_store_4x4(&saved);
#endif
    const uint32_t pulse = motion->kind == DOTR_MODEL_PULSE ? dotr_f2i_sat(motion->time[0]) : 0;
    for (size_t i = 0; i < count; ++i) {
        const dotr_model_pose_node_t *node = &nodes[i];
        const dotr_model_pose_t *parent = node->parent < 0 ? &root : &out[node->parent];
        dotr_model_pose_t *pose = &out[i];
        float translation[4], scale[3];
        int rotation[3];
        const int flags = sample_node(node, i, motion, pulse, translation, rotation, scale);
        if (i == 0 && root_translation)
            __builtin_memcpy(root_translation, translation, sizeof(node->translation));
        float matrix[16];
        if (!(flags & 2))
            RhGeom_GetRotXYZMatrix(matrix, rotation);
#ifdef DOTR_DC_SHZ_GEOMETRY
        /* Pose records have float alignment. Use the word-load path
         * when the parent basis cannot use doubleword transfers. */
        if ((flags & 3) != 3)
            shz_xmtrx_load_unaligned_4x4(parent->position_basis);
#endif
        /* Inherit only the columns this node does not replace. */
        if (!(flags & 1)) {
            for (int lane = 0; lane < 3; ++lane)
                translation[lane] *= parent->cumulative_scale[lane];
            translation[3] = 1.0f;
#ifdef DOTR_DC_SHZ_GEOMETRY
            shz_vec4_t t = shz_vec4_init(translation[0], translation[1], translation[2], 1.0f);
            t = shz_xmtrx_transform_vec4(t);
            store_column(pose->position_basis + 12, t);
#else
            dotr_transform(parent->position_basis, translation, &pose->position_basis[12]);
#endif
        } else {
            __builtin_memcpy(&pose->position_basis[12], &parent->position_basis[12], 4 * sizeof(float));
        }
        if (!(flags & 2)) {
#ifdef DOTR_DC_SHZ_GEOMETRY
            for (int c = 0; c < 3; ++c) {
                const float *col = matrix + 4*c;
                shz_vec4_t v = shz_vec4_init(col[0], col[1], col[2], col[3]);
                store_column(pose->position_basis + 4*c, shz_xmtrx_transform_vec4(v));
            }
            /* Normal columns are tightly packed XYZ, with independent
             * lighting scale. Never use the projected position basis. */
            shz_mat3x3_t normals;
            _Static_assert(sizeof(normals) == sizeof(parent->normal_basis), "normal matrix layout");
            __builtin_memcpy(&normals, parent->normal_basis, sizeof(normals));
            shz_xmtrx_load_3x3(&normals);
            for (int c = 0; c < 3; ++c) {
                const float *col = matrix + 4*c;
                shz_vec4_t n = shz_xmtrx_transform_vec4(shz_vec4_init(col[0], col[1], col[2], 0.0f));
                pose->normal_basis[c][0] = n.x;
                pose->normal_basis[c][1] = n.y;
                pose->normal_basis[c][2] = n.z;
            }
#else
            for (int c = 0; c < 3; ++c) {
                const float *col = &matrix[4*c];
                dotr_transform(parent->position_basis, col, &pose->position_basis[4*c]);
                for (int r = 0; r < 3; ++r)
                    pose->normal_basis[c][r] = (parent->normal_basis[0][r] * col[0] +
                                                parent->normal_basis[1][r] * col[1]) +
                                                parent->normal_basis[2][r] * col[2] + 0.0f;
            }
#endif
        } else {
            __builtin_memcpy(pose->position_basis, parent->position_basis, 12 * sizeof(float));
            __builtin_memcpy(pose->normal_basis, parent->normal_basis, sizeof(pose->normal_basis));
        }
        for (int lane = 0; lane < 3; ++lane) {
            const float inherited = parent->cumulative_scale[lane];
            pose->cumulative_scale[lane] = flags & 4 ? inherited : inherited * scale[lane];
        }
    }
#ifdef DOTR_DC_SHZ_GEOMETRY
    shz_xmtrx_load_4x4(&saved);
#endif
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
    /* Stage all results so position can overlap the input pose. */
    const float *m = pose->position_basis;
    float result[16];
#ifdef DOTR_DC_SHZ_GEOMETRY
    /* Diagonal scale: only the three basis columns change. */
    for (int c = 0; c < 3; ++c) {
        shz_vec4_t column;
        __builtin_memcpy(&column, m + 4*c, sizeof(column));
        column = shz_vec4_scale(column, s[c]);
        __builtin_memcpy(result + 4*c, &column, sizeof(column));
    }
    __builtin_memcpy(result + 12, m + 12, 4 * sizeof(float));
#else
    for (int r = 0; r < 4; ++r) {
        const float a = m[r], b = m[4+r], c = m[8+r], d = m[12+r];
        const float az = a * 0.0f, bz = b * 0.0f, cz = c * 0.0f, dz = d * 0.0f;
        result[r] = ((a * s[0] + bz) + cz) + dz;
        result[4+r] = ((az + b * s[1]) + cz) + dz;
        result[8+r] = ((az + bz) + c * s[2]) + dz;
        result[12+r] = ((az + bz) + cz) + d;
    }
#endif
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
#ifdef DOTR_DC_SHZ_GEOMETRY
    /* One projection load for the entire skeleton. Leave the three normal
     * columns at the end of each 112-byte joint record untouched. */
    if (!count) return;
    shz_mat4x4_t saved;
    shz_xmtrx_store_4x4(&saved);
    shz_xmtrx_load_unaligned_4x4(view_to_screen);
    for (size_t i = 0; i < count; ++i, record += 112) {
        for (int c = 0; c < 4; c++) {
            shz_vec4_t column;
            __builtin_memcpy(&column, record + 16*c, sizeof(column));
            column = shz_xmtrx_transform_vec4(column);
            __builtin_memcpy(record + 16*c, &column, sizeof(column));
        }
    }
    shz_xmtrx_load_4x4(&saved);
#else
    for (size_t i = 0; i < count; ++i, record += 112)
        dotr_multiply(record, view_to_screen, record);
#endif
}

int dotr_model_pose_volume(const dotr_model_pose_t *pose, const dotr_model_pose_node_t *nodes,
                           const dotr_model_node_sphere_t *bounds, size_t count,
                           const dotr_model_volume_t *volume, float translation_factor)
{
    int flags = 0;
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].flags & 0x8000)
            continue;
        const float *m = pose[i].position_basis;
        float view_center[3];
        const float *s = pose[i].cumulative_scale;
        float largest = s[0];
        if (largest < s[1])
            largest = s[1];
        if (largest < s[2])
            largest = s[2];
        const float radius = bounds[i].radius * (translation_factor * largest);
        /* Only XYZ enter the sphere test. Keep scale on the basis, not
         * the center: reassociating can move a node across a tangent. */
        const float *local = bounds[i].center;
        for (int r = 0; r < 3; ++r)
            view_center[r] = (((m[r] * s[0]) * local[0] + (m[4+r] * s[1]) * local[1]) +
                              (m[8+r] * s[2]) * local[2]) + m[12+r];
        flags |= dotr_model_volume_sphere(volume, view_center, radius);
        if (flags == (DOTR_MODEL_VOLUME_VISIBLE | DOTR_MODEL_VOLUME_VIEWPORT | DOTR_MODEL_VOLUME_GUARD))
            break;
    }
    return flags;
}
