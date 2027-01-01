/* 3D helpers: projection to the screen, sample depths (Ex3d_*). */

#include "common.h"
#include "dreamcast/geom_transform.h"
#include "dreamcast/effect_screen.h"
#include "effect_billboard.inc"
#include "dreamcast/projected_xyz.h"

typedef struct {
    f32 x, y, z, w;
} Vec4_00205440;

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
int dotr_effect_project_xy(const void *point, const void *view, float *x, float *y, float *w) {
    _Alignas(16) float v[4];
    dotr_geom_transform_points(v, view, point, 1);
    const float q = 1.0f / v[3];
    const float sx = v[0] * q, sy = v[1] * q, z = v[2] * q;
    if (!(sx >= 0 && sx <= 4095 && sy >= 0 && sy <= 4095 && z >= 1 && z <= 16777215))
        return 0;
    *x = sx;
    *y = sy;
    if (w) *w = v[3];
    return 1;
}

/* Projects point `point` to the screen with `matrix` (or the world-screen one); its screen x, y and z through
   `out` and its pre-divide W through optional `outW`. Returns 0 off screen. */
s32 Ex3d_RotTransPers(void *point, void *matrix, void *out, f32 *outW) {
    f32 mtx[16];
    Vec4_00205440 v;
    f32 inv;

    if (matrix == NULL) {
        RhView_GetWorldScreenMatrix(mtx);
        matrix = mtx;
    }
    dotr_geom_transform_points(&v, matrix, point, 1);
    inv = 1.0f / v.w;
    v.x *= inv;
    v.y *= inv;
    v.z *= inv;
    if (v.z < 1.0f || !(v.z <= 16777215.0f) || v.x < 0.0f || !(v.x <= 4095.0f) ||
        v.y < 0.0f || !(v.y <= 4095.0f)) {
        return 0;
    }
    /* The range gate makes each conversion valid as a signed FTRC. */
    u16 x = (s32)(16.0f * v.x);
    u16 y = (s32)(16.0f * v.y);
    u32 z = (s32)v.z;
    dotr_store_projected_xyz(out, x, y, z);
    if (outW != NULL) {
        *outW = v.w;
    }
    return 1;
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

/* The camera's look direction (view `view`). */
f32 Ex3d_GetLookVector(void *out) {
    f32 *look;

    look = SzView_GetLook(0);
    SzView_GetLookVector(0, (s32)out);
    return *look;
}

/* The camera's look matrix (view `view`). */
void Ex3d_GetLookMatrix(void *out) {
    SzView_GetLookMatrix(0, out);
}

/* The camera's look matrix with its roll (view `view`). */
void Ex3d_GetLookMatrixWithRoll(void *out) {
    SzView_GetLookMatrixWithRoll(0, (s32)out);
}

/* The 3D point under screen point (x, y) at the card distance into `out`. */
void Ex3d_GetPointOnScreen(void *out, f32 fparg0, f32 fparg1) {
    f32 matrix[4][4];
    f32 *vector = out;

    vector[0] = fparg0;
    vector[1] = fparg1;
    vector[2] = SzView_GetScreenDistance(0);
    vector[3] = 1.0f;
    RhView_GetWorldViewMatrix(matrix);
    RhGeom_InvertMatrix(matrix, matrix);
    RhGeom_MulMatrixVector(vector, matrix, vector);
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif

static f32 sample_projection_row(const f32 matrix[4][4], const f32 vector[4], int row) {
    f32 value = matrix[0][row] * vector[0] + matrix[1][row] * vector[1];
    value = value + matrix[2][row] * vector[2];
    return value + matrix[3][row] * vector[3];
}

static inline __attribute__((always_inline)) void sample_view_point(void *point, f32 bias, f32 vector[4], f32 projection[4][4]) {
    f32 world_view[4][4];
    RhView_GetWorldViewMatrix(world_view);
    RhView_GetViewScreenMatrix(projection);
    ((f32 *)point)[3] = 1.0f;
    RhGeom_MulMatrixVector(vector, world_view, point);
    vector[2] -= bias;
}

s32 Ex3d_GetSampleZ(void *point, f32 bias) {
    f32 vector[4], projection[4][4];
    sample_view_point(point, bias, vector, projection);
    const f32 w = sample_projection_row(projection, vector, 3);
    if (w <= 0.0f)
        return 0xFFFFF6;

    const f32 z = sample_projection_row(projection, vector, 2);
    if (z <= 0.0f)
        return 0;
    return func_001A23B0(z / w);
}

f32 Ex3d_GetSampleW(void *point, f32 bias) {
    f32 vector[4], projection[4][4];
    sample_view_point(point, bias, vector, projection);
    return sample_projection_row(projection, vector, 3);
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
