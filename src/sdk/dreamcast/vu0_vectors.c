/* Native SH-4 implementation of full-vector operations. The EE routines
 * load every input quadword before storing, including on in-place calls. */
#include "dreamcast/geom_transform.h"
#include "dreamcast/matrix_math.h"
#include "dreamcast/model_normal.h"

/* Copy through aligned locals. The caller's byte spans may overlap. */
typedef struct { float lane[4]; } Vector;
_Static_assert(sizeof(Vector)==16, "four word lanes");

static Vector load_vector(const void *p) {
    Vector v;
    __builtin_memcpy(&v,p,sizeof(v));
    return v;
}

/* Coalesce the pinned inline tuple temporaries in the five lane-wise
 * functions. The existing matrix-product path keeps its compile options. */
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
#include <sh4zam/shz_vector.h>
#include <sh4zam/shz_trig.h>

static inline __attribute__((always_inline)) shz_vec4_t load_shz_vector(const void *src)
{
    shz_vec4_t value;
    __builtin_memcpy(&value, src, sizeof(value));
    return value;
}

_Static_assert(sizeof(shz_vec4_t) == sizeof(Vector), "VU0 XYZW storage");

void sceVu0AddVector(void *out, void *lhs, void *rhs) {
    shz_vec4_t result = shz_vec4_add(load_shz_vector(lhs), load_shz_vector(rhs));
    __builtin_memcpy(out, &result, sizeof(result));
}

void sceVu0SubVector(void *out, void *lhs, void *rhs) {
    shz_vec4_t result = shz_vec4_sub(load_shz_vector(lhs), load_shz_vector(rhs));
    __builtin_memcpy(out, &result, sizeof(result));
}

void sceVu0MulVector(void *out, void *lhs, void *rhs) {
    shz_vec4_t result = shz_vec4_mul(load_shz_vector(lhs), load_shz_vector(rhs));
    __builtin_memcpy(out, &result, sizeof(result));
}

void sceVu0ScaleVector(void *out, void *src, float scale) {
    shz_vec4_t result = shz_vec4_scale(load_shz_vector(src), scale);
    __builtin_memcpy(out, &result, sizeof(result));
}

void sceVu0TransMatrix(void *out, void *src, void *translation) {
    float m[16];
    Vector offset=load_vector(translation);
    __builtin_memcpy(m,src,sizeof(m));
    shz_vec3_t position = shz_vec3_init(m[12], m[13], m[14]);
    shz_vec3_t delta = shz_vec3_init(offset.lane[0], offset.lane[1], offset.lane[2]);
    shz_vec3_t translated = shz_vec3_add(position, delta);
    m[12] = translated.x;
    m[13] = translated.y;
    m[14] = translated.z;
    __builtin_memcpy(out,m,sizeof(m));
}

void dotr_geom_sincos_xyz(dotr_geom_sincos_t out[3], const int angles[3])
{
    for (int axis = 0; axis < 3; ++axis) {
        const shz_sincos_t pair = shz_sincosu16((uint16_t)angles[axis]);
        out[axis] = (dotr_geom_sincos_t){.sin = pair.sin, .cos = pair.cos};
    }
}

void dotr_model_root_normal_basis(float *out, const float *position)
{
    extern float func_001A6C60(float);
    for (int col = 0; col < 3; ++col, out += 4, position += 4) {
        const shz_vec3_t axis = shz_vec3_init(position[0], position[1], position[2]);
        const shz_vec3_t squares = shz_vec3_mul(axis, axis);
        const float squared = (squares.x + squares.y) + squares.z;
        /* The authored VU reciprocal square root saturates at zero. */
        const float inverse = squared == 0.0f
            ? 0x1.fffffep127f
            : (1.0f / 32760.0f) / func_001A6C60(squared);
        const shz_vec3_t normal = shz_vec3_scale(axis, inverse);
        out[0] = normal.x;
        out[1] = normal.y;
        out[2] = normal.z;
        out[3] = 0.0f;
    }
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif

void dotr_geom_transform_batch(void *out, const void *matrix, const void *src, int count)
{
    if (count <= 0)
        return;
    const unsigned char *columns = matrix;
    const shz_vec4_t x = load_shz_vector(columns);
    const shz_vec4_t y = load_shz_vector(columns + 16);
    const shz_vec4_t z = load_shz_vector(columns + 32);
    const shz_vec4_t w = load_shz_vector(columns + 48);

    const unsigned char *input = src;
    unsigned char *dest = out;
    for (int i = 0; i < count; ++i, input += 16, dest += 16) {
        const shz_vec4_t v = load_shz_vector(input);
        shz_vec4_t result = shz_vec4_add(shz_vec4_scale(x, v.x), shz_vec4_scale(y, v.y));
        result = shz_vec4_add(result, shz_vec4_scale(z, v.z));
        result = shz_vec4_add(result, shz_vec4_scale(w, v.w));
        __builtin_memcpy(dest, &result, sizeof(result));
    }
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

void sceVu0CopyVector(void *out, void *src) {
    __builtin_memmove(out,src,16);
}

void sceVu0CopyMatrix(void *out, void *src) {
    __builtin_memmove(out,src,64);
}

void sceVu0ApplyMatrix(void *out, void *matrix, void *src) {
    float scratch[16];
    const float *m = matrix;
    Vector v=load_vector(src), result;
    if (((uintptr_t)matrix & 3u) != 0) {
        __builtin_memcpy(scratch, matrix, sizeof(scratch));
        m = scratch;
    }
    dotr_transform(m,v.lane,result.lane);
    __builtin_memcpy(out,&result,sizeof(result));
}

void sceVu0MulMatrix(void *out, void *left, void *right) {
    dotr_multiply(out,left,right);
}
