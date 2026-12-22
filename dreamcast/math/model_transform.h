#ifndef DOTR_MODEL_TRANSFORM_H
#define DOTR_MODEL_TRANSFORM_H

#include <stdint.h>
#include <sh4zam/shz_matrix.h>
#include <sh4zam/shz_xmtrx.h>

static shz_vec4_t project(const float matrix[4][4], shz_vec4_t v)
{
#if SHZ_BACKEND == SHZ_SH4
    /* Native joint and method types guarantee the matrix alignment. */
    _Static_assert(_Alignof(shz_mat4x4_t) == 8, "SH4ZAM matrix alignment");
    const shz_mat4x4_t *transform = (const void *)matrix;
    return shz_mat4x4_transform_vec4(transform, v);
#else
    shz_vec4_t c0, c1, c2, c3;
    __builtin_memcpy(&c0, matrix[0], sizeof(c0));
    __builtin_memcpy(&c1, matrix[1], sizeof(c1));
    __builtin_memcpy(&c2, matrix[2], sizeof(c2));
    __builtin_memcpy(&c3, matrix[3], sizeof(c3));
    shz_vec4_t sum = shz_vec4_add(shz_vec4_scale(c0, v.x), shz_vec4_scale(c1, v.y));
    sum = shz_vec4_add(sum, shz_vec4_scale(c2, v.z));
    return shz_vec4_add(sum, shz_vec4_scale(c3, v.w));
#endif
}

static inline shz_vec4_t skin_position(const float matrix[4][4], shz_vec4_t v,
                                       bool joint_in_xmtrx)
{
#if SHZ_BACKEND == SHZ_SH4
    if (joint_in_xmtrx)
        return shz_xmtrx_transform_vec4(v);
#else
    (void)joint_in_xmtrx;
#endif
    return project(matrix, v);
}

static inline __attribute__((always_inline)) shz_vec3_t direct_rgb(const float basis[3][3], const int16_t normal[3])
{
    shz_vec3_t c0 = shz_vec3_init(basis[0][0], basis[0][1], basis[0][2]);
    shz_vec3_t c1 = shz_vec3_init(basis[1][0], basis[1][1], basis[1][2]);
    shz_vec3_t c2 = shz_vec3_init(basis[2][0], basis[2][1], basis[2][2]);
    shz_vec3_t sum = shz_vec3_add(shz_vec3_scale(c0, normal[0]), shz_vec3_scale(c1, normal[1]));
    return shz_vec3_add(sum, shz_vec3_scale(c2, normal[2]));
}

#endif
