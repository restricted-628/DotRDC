#ifdef DOTR_DREAMCAST
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#include "dreamcast/matrix_math.h"
#include "dreamcast/model_placement.h"

extern void RhGeom_GetRotXYZMatrix(void *out, void *angles);
extern void RhGeom_GetScaleRotXYZTransMatrix(void *out, void *scale, void *rotation,
                                             void *position);
extern void RhGeom_GetTransMatrix(void *out, float *position);

#ifdef DOTR_DC_FUSED_TRS
#include <sh4zam/shz_xmtrx.h>

/* Keep pivot translations separate: the second one is in the new basis.
 * In particular, projected parents require updating W as well as XYZ. */
static void translate(float matrix[16], const float p[3])
{
    const float v[4] = {p[0], p[1], p[2], 1.0f};
    dotr_transform(matrix, v, matrix + 12);
}

/* For exact quarter turns, post-multiplication only exchanges and negates
 * columns. Rotate the XY, ZX and YZ planes in that order. */
static void turn(float *a, float *b, unsigned angle)
{
    if (!(angle & 0xc000u)) return;
    for (int i = 0; i < 4; ++i) {
        float x = a[i], y = b[i];
        if (angle & 0x8000u) { x = -x; y = -y; }
        a[i] = angle & 0x4000u ? y : x;
        b[i] = angle & 0x4000u ? -x : y;
    }
}

void dotr_apply_trs(void *out, const void *parent, const void *scale,
                    const void *rotation, const void *translation)
{
    int r[3] = {0};
    shz_vec3_t s = shz_vec3_init(1, 1, 1), t = shz_vec3_init(0, 0, 0);
    if (scale) __builtin_memcpy(s.e, scale, 12);
    if (rotation) __builtin_memcpy(r, rotation, 12);
    if (translation) __builtin_memcpy(t.e, translation, 12);

    const unsigned phase = (unsigned)(r[0] | r[1] | r[2]) & 0xffffu;
    if (!(phase & 0x3fffu)) {
        float *dst = out;
        if (parent != out) __builtin_memcpy(dst, parent, 64);
        if (translation) translate(dst, t.e);
        if (phase) {
            turn(dst, dst+4, r[2]);
            turn(dst+8, dst, r[1]);
            turn(dst+4, dst+8, r[0]);
        }
        if (scale)
            for (int c = 0; c < 3; ++c)
                for (int i = 0; i < 4; ++i)
                    dst[c*4+i] *= s.e[c];
    } else {
        shz_mat4x4_t saved;
        shz_xmtrx_store_4x4(&saved);
        shz_xmtrx_load_unaligned_4x4(parent);
        shz_xmtrx_trs_zyx_u16(&t, r[2], r[1], r[0], &s);
        shz_xmtrx_store_unaligned_4x4(out);
        shz_xmtrx_load_4x4(&saved);
    }
}
#endif

void dotr_model_to_view(float out[16], const float parent[16],
                        const dotr_model_placement_t *placement)
{
#ifdef DOTR_DC_FUSED_TRS
    const int *r = placement->local_rotation;
    if ((r[0] | r[1] | r[2]) & 0xffff)
        dotr_apply_trs(out, parent, NULL, r, placement->position);
    else {
        if (out != parent) __builtin_memcpy(out, parent, 64);
        translate(out, placement->position);
    }
    dotr_apply_trs(out, out, placement->scale, placement->rotation,
                   placement->recenter ? placement->pivot_offset : NULL);
    if (placement->recenter)
        translate(out, placement->pivot_origin);
#else
    float current[16], local[16], columns[12];
    const float translation[4] = {
        placement->position[0], placement->position[1], placement->position[2], 1.0f
    };
    __builtin_memcpy(current, parent, sizeof(current));
    dotr_transform(parent, translation, current + 12);
    RhGeom_GetRotXYZMatrix(local, (void *)placement->local_rotation);
    for (int i = 0; i < 3; ++i)
        dotr_transform(current, local + 4*i, columns + 4*i);
    __builtin_memcpy(current, columns, sizeof(columns));

    RhGeom_GetScaleRotXYZTransMatrix(local, (void *)placement->scale,
                                    (void *)placement->rotation,
                                    placement->recenter ? (void *)placement->pivot_offset : 0);
    dotr_multiply(out, current, local);
    if (placement->recenter) {
        RhGeom_GetTransMatrix(local, (float *)placement->pivot_origin);
        dotr_multiply(out, out, local);
    }
#endif
}
#endif
