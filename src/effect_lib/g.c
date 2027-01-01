/* Geometry and effect math. */
#include "common.h"

/* Whether unit `id`'s model is in front of (1) or behind (-1) the board's centre line. */
s32 GGet_ModelPosZSign(s32 id) {
    f32 v[4];
    s32 ret;

    ret = 1;
    SzEffect_GetModelPos2(id, v);
    if (v[2] < 0.0f) {
        ret = -1;
    }
    return ret;
}

/* A wave-shaped fade value (0..1) for frame `frame` of `length`, with power `power`. */
f32 GCalc_Trans(s32 frame, s32 length, s32 power) {
    f32 wave;

    wave = func_001A6B70(6.2831855f * ((f32) ((s32) ((length - frame) << 0x10) / (s32) (length * 5)) / 65536.0f));
    return 1.0f - func_001A6C48(wave / func_001A6B70(1.2566179f), (f32) power);
}

typedef struct {
    u32 values[4];
} Config_00100E00;

/* Zero rotation about all axes; the fourth word is the original vector tag. */
static const Config_00100E00 D_0028C210={{0,0,0,1}};

/* Rotates matrix `matrix` by `angle` around axis `axis` (0 x, 1 y, 2 z). */
void GRot_Matrix(void *matrix, s32 angle, s32 axis) {
    Config_00100E00 values;
    u32 *words = (u32 *)&values;

    values = D_0028C210;
    angle &= 0xFFFF;
    words[axis] = angle;
    RhGeom_RotXYZMatrix((s32)matrix, words);
}

#ifndef GAME_H
/* The game translation unit already declares this global with its local type. */
typedef struct {
    unsigned int values[4];
} Config_00100E00;

extern Config_00100E00 D_0028C210;
#endif

/* Builds a matrix turning the z axis onto `vector`. */
void GVec2RotMat_Z(void *matrix, const void *input) {
    f32 vector[3];
    Config_00100E00 rotationZ;
    Config_00100E00 rotationY;
    f32 xSquared;
    s64 angleZ;
    s64 angleY;

    RhGeom_UnitMatrix(matrix);
    __builtin_memcpy(vector,input,sizeof(vector));
    angleZ = func_001A22C0(65536.0f * (func_001A6C18(vector[1], vector[0]) / 6.2831855f));
    rotationZ = D_0028C210;
    ((s32 *)&rotationZ)[2] = angleZ & 0xFFFF;
    RhGeom_RotXYZMatrix((s32)matrix, (u32 *)&rotationZ);
    __builtin_memcpy(vector,input,sizeof(vector));
    xSquared = func_001A6C48(vector[0], 2.0f);
    angleY = func_001A22C0(65536.0f * (func_001A6C18(func_001A6C60(xSquared + func_001A6C48(vector[1], 2.0f)), vector[2]) / 6.2831855f));
    rotationY = D_0028C210;
    ((s32 *)&rotationY)[1] = angleY & 0xFFFF;
    RhGeom_RotXYZMatrix((s32)matrix, (u32 *)&rotationY);
}


/* 1 until `value` passes `end`, then falling from 1 as it nears `start` (a fade-out ramp). */
f32 GCalc_Decrease(f32 value, f32 start, f32 end) {
    f32 result;

    result = 1.0f;
    if (!(value <= end)) {
        result = (value - start) / (end - start);
    }
    return result;
}

/* `value` / `length`, at most 1 (a fade-in ramp). */
f32 GCalc_Increase(f32 value, f32 length) {
    f32 result;

    result = 1.0f;
    if (value < length) {
        result = value / length;
    }
    return result;
}

/* `value` clamped to low..high. */
s32 GWithin_LimitsI(s32 value, s32 low, s32 high) {
    if (value < low) {
        value = low;
    } else if (high < value) {
        value = high;
    }
    return value;
}

extern f32 g_rand_f[4][32][3];

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif

/* Rotates a matrix around one axis. */
static inline void rotate_00101080(void *matrix, s32 angle, s32 axis) {
    Config_00100E00 values;
    u32 *words = (u32 *)&values;

    values = D_0028C210;
    angle &= 0xFFFF;
    words[axis] = angle;
    RhGeom_RotXYZMatrix((s32)matrix, words);
}

static inline __attribute__((always_inline))
f32 random_direction_lane(void) {
    const u32 bank = ((u32)func_0019A5C8() >> 23) & 3u;
    const u32 row = ((u32)func_0019A5C8() >> 23) & 31u;
    const u32 lane = ((u32)func_0019A5C8() >> 23) % 3u;
    const f32 sign = ((u32)func_0019A5C8() & (1u << 23)) ? 1.0f : -1.0f;
    return sign * g_rand_f[bank][row][lane];
}

/* A random direction of length `scale` into `vector`. */
void GSet_RandVector(void *destination, f32 scale) {
    f32 *vector = destination;
    f32 matrix[16];
    vector[0] = random_direction_lane();
    vector[1] = random_direction_lane();
    vector[2] = random_direction_lane();
    vector[3] = 1.0f;
    dotr_vec4_scale(vector, vector, scale);
    RhGeom_UnitMatrix(matrix);
    rotate_00101080(matrix, (s32)(((u32)func_0019A5C8() >> 23) << 8), 0);
    rotate_00101080(matrix, (s32)(((u32)func_0019A5C8() >> 23) << 8), 1);
    rotate_00101080(matrix, (s32)(((u32)func_0019A5C8() >> 23) << 8), 2);
    dotr_mat4_apply(vector, matrix, vector);
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

typedef struct Point_00101430 {
    u16 x;
    u16 y;
} Point_00101430;

typedef struct Vec4_00101430 {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Vec4_00101430;

/* Whether screen triangle (a, b, c) faces the camera. */
s32 GJudge_FrontBack2(void *aIn, void *bIn, void *cIn) {
    Point_00101430 *a = aIn;
    Point_00101430 *b = bIn;
    Point_00101430 *c = cIn;
    s32 result = 1;
    f32 normal[4];
    Vec4_00101430 verts[3];

    verts[0].x = (u32)a->x;
    verts[0].y = (u32)a->y;
    verts[0].z = 0.0f;
    verts[0].w = 1.0f;
    verts[1].x = (u32)b->x;
    verts[1].y = (u32)b->y;
    verts[1].z = 0.0f;
    verts[1].w = 1.0f;
    verts[2].x = (u32)c->x;
    verts[2].y = (u32)c->y;
    verts[2].z = 0.0f;
    verts[2].w = 1.0f;
    Ex3d_GetSurfaceNormal(3, verts, normal);
    if (!(normal[2] < 0.0f)) {
        result = 0;
    }
    return result;
}
