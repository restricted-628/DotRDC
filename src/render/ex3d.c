/* 3D helpers: projection to the screen, sample depths (Ex3d_*). */

#include "common.h"
#ifdef DOTR_DREAMCAST
#include "dreamcast/geom_transform.h"
#include "dreamcast/effect_screen.h"
#include "effect_billboard.inc"
#include "dreamcast/projected_xyz.h"
#include "dreamcast/overlay_projection_work.h"
_Alignas(16) dotr_overlay_projection_work_t dotr_overlay_projection_work;
_Alignas(16) unsigned char dotr_effect_scratchpad[0x4000];
#endif

typedef struct {
    f32 x, y, z, w;
} Vec4_00205440;

typedef union {
    struct {
        u16 x;
        u16 y;
    } xy;
    struct {
        u64 xy : 32;
        u64 z : 24;
        u64 f : 8;
    } bits;
} Xyz_00205440;

#if defined(DOTR_DREAMCAST) && defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#ifdef DOTR_DREAMCAST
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
#endif

/* Projects point `point` to the screen with `matrix` (or the world-screen one); its screen x, y and z through
   `out` and its pre-divide W through optional `outW`. Returns 0 off screen. */
s32 Ex3d_RotTransPers(void *point, void *matrix, void *out, f32 *outW) {
    f32 mtx[16];
    Vec4_00205440 v;
    f32 inv;

#ifndef DOTR_DREAMCAST
    v = *(Vec4_00205440 *)point;
#endif
    if (matrix == NULL) {
        RhView_GetWorldScreenMatrix(mtx);
        matrix = mtx;
    }
#ifdef DOTR_DREAMCAST
    dotr_geom_transform_points(&v, matrix, point, 1);
#else
    RhGeom_PushMatrix((s32)matrix);
    v.w = 1.0f;
    RhGeom_MulMatrixVector(&v, NULL, &v);
    RhGeom_PopMatrix();
#endif
    inv = 1.0f / v.w;
    v.x *= inv;
    v.y *= inv;
    v.z *= inv;
    if (v.z < 1.0f || !(v.z <= 16777215.0f) || v.x < 0.0f || !(v.x <= 4095.0f) ||
        v.y < 0.0f || !(v.y <= 4095.0f)) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    /* The range gate makes each conversion valid as a signed FTRC. */
    u16 x = (s32)(16.0f * v.x);
    u16 y = (s32)(16.0f * v.y);
    u32 z = (s32)v.z;
    dotr_store_projected_xyz(out, x, y, z);
#else
    ((Xyz_00205440 *)out)->xy.x = func_001A23B0(16.0f * v.x);
    ((Xyz_00205440 *)out)->xy.y = func_001A23B0(16.0f * v.y);
    ((Xyz_00205440 *)out)->bits.z = func_001A23B0(v.z);
#endif
    if (outW != NULL) {
        *outW = v.w;
    }
    return 1;
}

#if defined(DOTR_DREAMCAST) && defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

typedef union Vertex_00205630 {
    struct {
        u16 x;
        u16 y;
        u32 zflags;
    } coords;
    struct {
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 flags : 8;
    } bits;
} Vertex_00205630;

#ifdef DOTR_DREAMCAST
#include "project_quad_vertices.inc"
#else
/* Projects `count` points with `matrix` into a draw packet, working out each one's Q. */
s32 Ex3d_RotTransPersAuto(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 *arg4) {
    f32 matrix[4][4];
    f32 *input = (f32 *)arg0;
    Vertex_00205630 *vertex = (Vertex_00205630 *)(arg3 + 0x10);
    u64 *tags = (u64 *)(arg3 + 8);
    u64 flags = *tags;
    s32 count = 0;
    u16 length = *(u16 *)arg3;
    f32 sum = 0.0f;
    s32 i;

    if (arg2 == 0) {
        RhView_GetWorldScreenMatrix(matrix);
        arg2 = (s32)matrix;
    }
    for (i = 0; i < length; i++, flags >>= 4) {
        if ((flags & 0xF) == 4) {
            input[3] = 1.0f;
            input += 4;
            count++;
        }
    }
    RhGeom_PushMatrix(arg2);
    RhGeom_MulMatrixVectorArray(arg1, 0, arg0, count);
    RhGeom_PopMatrix();

    flags = *tags;
    for (i = 0; i < length; i++, vertex++, flags >>= 4) {
        if ((flags & 0xF) == 4) {
            f32 *output = (f32 *)arg1;
            f32 reciprocal = 1.0f / output[3];
            output[0] *= reciprocal;
            output[1] *= reciprocal;
            output[2] *= reciprocal;
            if (output[2] < 1.0f || !(output[2] <= 16777215.0f) ||
                output[0] < 0.0f || !(output[0] <= 4095.0f) ||
                output[1] < 0.0f || !(output[1] <= 4095.0f)) {
                return 0;
            }
            vertex->coords.x = func_001A23B0(16.0f * output[0]);
            vertex->coords.y = func_001A23B0(16.0f * output[1]);
            vertex->bits.z = func_001A23B0(output[2]);
            sum += output[3];
            arg1 += 0x10;
        }
    }
    if (arg4 != NULL) {
        *arg4 = sum / (f32)count;
    }
    return 1;
}
#endif

typedef struct Packet_002058D0 {
    u16 count;
    u16 flags;
    u32 padding;
    u64 types;
    u8 data[1];
} Packet_002058D0;

typedef struct Packed_002058D0 {
    u64 xy : 32;
    u64 z : 24;
    u64 fog : 8;
} Packed_002058D0;

#if defined(DOTR_DREAMCAST) && defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif

#ifdef DOTR_DREAMCAST
/* Regular RGBAQ/ST/XYZ and RGBAQ/XYZ groups. */
static inline __attribute__((always_inline))
s32 calcq_packet_vertices(u16 count, u64 types) {
    if (count == 12 && types == 0x421421421421ULL)
        return 4;
    if (count == 9 && types == 0x421421421ULL)
        return 3;
    if (count == 8 && types == 0x41414141)
        return 4;
    return 0;
}
#endif

/* Projects points with `matrix` into `packet` with their Q (perspective) values. */
s32 Ex3d_RotTransPersAutoCalcQ(void *src MW_ALIGN(16), void *work, void *matrix, void *packet, f32 *average) {
    f32 local_matrix[16];
    f32 *vertices = work;
    f32 *input = src;
    u64 *type_word = &((Packet_002058D0 *)packet)->types;
    f32 *attribute1 = NULL;
    f32 *attribute2 = NULL;
    u8 *entry = ((Packet_002058D0 *)packet)->data;
    u64 types = *type_word;
    u16 count = ((Packet_002058D0 *)packet)->count;
    f32 total = 0.0f;
    s32 scale_attributes = 0;
    s32 vertex_count = 0;
    u16 flags = ((Packet_002058D0 *)packet)->flags;
    s32 i;

    if (!(flags & 0x800) && (flags & 0x20) && (flags & 0x10)) {
        scale_attributes = 1;
    }
    if (matrix == 0) {
        RhView_GetWorldScreenMatrix(local_matrix);
        matrix = local_matrix;
    }
#ifdef DOTR_DREAMCAST
    vertex_count = calcq_packet_vertices(count, types);
    if (vertex_count) {
        input[3] = 1.0f;
        input[7] = 1.0f;
        input[11] = 1.0f;
        if (vertex_count == 4)
            input[15] = 1.0f;
    } else
#endif
    for (i = 0; i < (u16)count; i++) {
        if ((types & 0xF) == 4) {
            input[3] = 1.0f;
            input += 4;
            vertex_count++;
        }
        types >>= 4;
    }
#ifdef DOTR_DREAMCAST
    dotr_geom_transform_batch(vertices, matrix, src, vertex_count);
    /* Legacy packet writes can overlap the work array. Only the disjoint
       route can reuse the already range-checked Y and Z values. */
    const uintptr_t packet_address = (uintptr_t)packet;
    const uintptr_t work_address = (uintptr_t)work;
    const int separate = packet_address >= work_address
        ? packet_address - work_address >= (u32)vertex_count * 16u
        : work_address - packet_address >= 16u + (u32)count * 8u;
#else
    RhGeom_PushMatrix((s32)matrix);
    RhGeom_MulMatrixVectorArray(vertices, 0, src, vertex_count);
    RhGeom_PopMatrix();
#endif
    types = *type_word;
#ifdef DOTR_DREAMCAST
    /* The tag word may have been overwritten by overlapping scratch. */
    const s32 packed_count = calcq_packet_vertices(count, types);
    s32 stride = 8;
    if (packed_count) {
        stride = count == 8 ? 16 : 24;
        count = packed_count;
        entry += stride - 8;
        types = 0x4444;
    }
    for (i = 0; i < (u16)count; i++, entry += stride, types >>= 4) {
#else
    for (i = 0; i < (u16)count; i++, entry += 8, types >>= 4) {
#endif
        s32 kind = types & 0xF;
        switch (kind) {
        case 1:
            attribute1 = (f32 *)entry;
            break;
        case 2:
            attribute2 = (f32 *)entry;
            break;
        case 4: {
            f32 reciprocal = 1.0f / vertices[3];
            f32 x, y, z;

#ifdef DOTR_DREAMCAST
            if (stride == 24) {
                attribute1 = (f32 *)(entry - 16);
                attribute2 = (f32 *)(entry - 8);
            }
#endif
            if (scale_attributes && attribute1 != NULL && attribute2 != NULL) {
                attribute1[1] = reciprocal;
                attribute1 = NULL;
                attribute2[0] *= reciprocal;
                attribute2[1] *= reciprocal;
                attribute2 = NULL;
            }
            vertices[0] *= reciprocal;
            vertices[1] *= reciprocal;
            z = vertices[2] * reciprocal;
            vertices[2] = z;
            if (z < 1.0f || !(z <= 16777215.0f) ||
                (x = vertices[0]) < 0.0f || !(x <= 4095.0f) ||
                (y = vertices[1]) < 0.0f || !(y <= 4095.0f)) {
                return 0;
            }
#ifdef DOTR_DREAMCAST
            if (separate) {
                *(s16 *)(entry + 0) = (s32)(16.0f * x);
                *(s16 *)(entry + 2) = (s32)(16.0f * y);
                ((Packed_002058D0 *)entry)->z = (s32)z;
            } else {
#endif
                *(s16 *)(entry + 0) = func_001A23B0(16.0f * x);
                *(s16 *)(entry + 2) = func_001A23B0(16.0f * vertices[1]);
                ((Packed_002058D0 *)entry)->z = func_001A23B0(vertices[2]);
#ifdef DOTR_DREAMCAST
            }
#endif
            total += vertices[3];
            vertices += 4;
            break;
        }
        }
    }
    if (average != 0) {
        *average = total / (f32)vertex_count;
    }
    return 1;
}

#if defined(DOTR_DREAMCAST) && defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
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
#ifdef DOTR_DREAMCAST
void Ex3d_GetLookMatrix(void *out) {
    SzView_GetLookMatrix(0, out);
#else
void Ex3d_GetLookMatrix(s32 view) {
    SzView_GetLookMatrix(0, view);
#endif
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

#if defined(DOTR_DREAMCAST)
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
#else
/* The GS depth of point `point` (moved by `bias`). */
s32 Ex3d_GetSampleZ(void *point, f32 bias) {
    f32 vector[4];
    f32 matrix1[4][4];
    f32 matrix2[4][4];

    RhView_GetWorldViewMatrix(matrix1);
    RhView_GetViewScreenMatrix(matrix2);
    ((f32 *)point)[3] = 1.0f;
    RhGeom_MulMatrixVector(vector, matrix1, point);
    vector[2] -= bias;
    RhGeom_MulMatrixVector(vector, matrix2, vector);
    if (vector[3] <= 0.0f) {
        return 0xFFFFF6;
    }
    if (vector[2] <= 0.0f) {
        return 0;
    }
    return func_001A23B0(vector[2] / vector[3]);
}

/* The perspective W of point `point` (moved by `bias`). */
f32 Ex3d_GetSampleW(void *point, f32 bias) {
    f32 vector[4];
    f32 matrix1[4][4];
    f32 matrix2[4][4];

    RhView_GetWorldViewMatrix(matrix1);
    RhView_GetViewScreenMatrix(matrix2);
    ((f32 *)point)[3] = 1.0f;
    RhGeom_MulMatrixVector(vector, matrix1, point);
    vector[2] -= bias;
    RhGeom_MulMatrixVector(vector, matrix2, vector);
    return vector[3];
}
#endif
