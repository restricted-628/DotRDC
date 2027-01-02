/* SH-4 vector operations support in-place calls. Load all input lanes
 * before storing any result, including for packed operands. */
#include "dreamcast/geom_transform.h"
#include "dreamcast/native_math.h"
#include "dreamcast/matrix_math.h"
#include "dreamcast/model_normal.h"

/* Coalesce the pinned inline tuple temporaries in the five lane-wise
 * functions. The existing matrix-product path keeps its compile options. */
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
#include <sh4zam/shz_vector.h>
#include <sh4zam/shz_matrix.h>
#include "dreamcast/phase_math.h"
#include "dreamcast/geom_state.h"
#include <sh4zam/shz_xmtrx.h>

typedef float __attribute__((may_alias)) dotr_float_word_t;

static inline __attribute__((always_inline)) shz_vec4_t load_float_words(const void *src)
{
    const dotr_float_word_t *lane = src;
    return shz_vec4_init(lane[0], lane[1], lane[2], lane[3]);
}

static inline __attribute__((always_inline)) void store_float_words(void *dst, shz_vec4_t value)
{
    dotr_float_word_t *lane = dst;
    lane[0] = value.x;
    lane[1] = value.y;
    lane[2] = value.z;
    lane[3] = value.w;
}

static inline __attribute__((always_inline)) shz_vec4_t load_vector_bytes(const void *src)
{
    shz_vec4_t value;
    __builtin_memcpy(&value, src, sizeof(value));
    return value;
}

static inline __attribute__((always_inline)) shz_vec4_t load_shz_vector(const void *src)
{
    return ((uintptr_t)src & (_Alignof(float) - 1u)) == 0
        ? load_float_words(src) : load_vector_bytes(src);
}

static inline __attribute__((always_inline)) void store_shz_vector(void *dst, shz_vec4_t value)
{
    if (((uintptr_t)dst & (_Alignof(float) - 1u)) == 0)
        store_float_words(dst, value);
    else
        __builtin_memcpy(dst, &value, sizeof(value));
}

_Static_assert(sizeof(shz_vec4_t) == 4 * sizeof(float), "four packed float lanes");

#ifdef DOTR_DC_SHZ_GEOMETRY
/* Some model and effect records are byte-packed, and a three-float input
 * need not have a readable fourth lane. */
_Static_assert(sizeof(shz_vec3_t) == 3 * sizeof(float), "packed XYZ");
static inline shz_vec3_t load_xyz(const void *p) {
    shz_vec3_t v;
    __builtin_memcpy(&v, p, sizeof(v));
    return v;
}

void RhGeom_NormalizeVector(void *storage) {
    /* FSRRA is approximate. Keep a collapsed axis zero and never touch W. */
    shz_vec3_t v = shz_vec3_normalize_safe(load_xyz(storage));
    __builtin_memcpy(storage, &v, sizeof(v));
}

float RhGeom_GetVectorScalor(const void *xyz) {
    return shz_vec3_magnitude(load_xyz(xyz));
}

float RhGeom_GetPointsDistance(float *a, float *b) {
    return shz_vec3_distance(load_xyz(a), load_xyz(b));
}

float RhGeom_InnerProduct(float *a, float *b) {
    return shz_vec3_dot(load_xyz(a), load_xyz(b));
}

void RhGeom_OuterProduct(float *out, float *a, float *b) {
    shz_vec4_t v = load_shz_vector(a);
    v.xyz = shz_vec3_cross(v.xyz, load_xyz(b));
    store_shz_vector(out, v);
}
#endif

void dotr_vec4_add(void *out, void *lhs, void *rhs) {
    shz_vec4_t result = shz_vec4_add(load_shz_vector(lhs), load_shz_vector(rhs));
    store_shz_vector(out, result);
}

void dotr_vec4_sub(void *out, void *lhs, void *rhs) {
    shz_vec4_t result = shz_vec4_sub(load_shz_vector(lhs), load_shz_vector(rhs));
    store_shz_vector(out, result);
}

void dotr_vec4_mul(void *out, void *lhs, void *rhs) {
    shz_vec4_t result = shz_vec4_mul(load_shz_vector(lhs), load_shz_vector(rhs));
    store_shz_vector(out, result);
}

void dotr_vec4_scale(void *out, void *src, float scale) {
    shz_vec4_t result = shz_vec4_scale(load_shz_vector(src), scale);
    store_shz_vector(out, result);
}

void dotr_mat4_translate_copy(void *out, void *src, void *translation) {
    const unsigned char *column = (const unsigned char *)src + 48;
    const shz_vec4_t position = load_shz_vector(column);
    const shz_vec4_t delta = load_shz_vector(translation);
    const shz_vec3_t translated = shz_vec3_add(position.xyz, delta.xyz);

    /* Resolve the new XYZ before any write, including when translation
       overlaps either matrix. In place, only XYZ needs to be written. */
    if (out != src)
        __builtin_memmove(out, src, 64);

    unsigned char *destination = (unsigned char *)out + 48;
    if (((uintptr_t)destination & (_Alignof(float) - 1u)) == 0) {
        dotr_float_word_t *lane = (void *)destination;
        lane[0] = translated.x;
        lane[1] = translated.y;
        lane[2] = translated.z;
    } else {
        __builtin_memcpy(destination, &translated, 3 * sizeof(float));
    }
}

static inline dotr_geom_sincos_t phase_pair(uint16_t phase)
{
    /* Preserve exact axis alignment, including zero rotation, when the
     * target's FSCA approximation leaves a residual at a quarter turn. */
    static const dotr_geom_sincos_t axes[4] = {
        {.sin=0, .cos=1}, {.sin=1, .cos=0}, {.sin=0, .cos=-1}, {.sin=-1, .cos=0}
    };
    if (!(phase & 0x3fff))
        return axes[phase >> 14];
    const shz_sincos_t pair = shz_sincosu16(phase);
    return (dotr_geom_sincos_t){.sin = pair.sin, .cos = pair.cos};
}

void dotr_geom_sincos_xyz(dotr_geom_sincos_t out[3], const int angles[3])
{
    for (int axis = 0; axis < 3; ++axis)
        out[axis] = phase_pair((uint16_t)angles[axis]);
}

#ifdef DOTR_DC_SHZ_GEOMETRY
/* Approximate FSCA replaces quarter-table interpolation. Keep the game's
 * distinct phase rounding for signed radians, including cosine's offset
 * before truncation. Fixed members retain the original call signatures. */
float RhMath_CosI(int angle) { return phase_pair((uint16_t)angle).cos; }
float RhMath_SinI(int angle) { return phase_pair((uint16_t)angle).sin; }
float RhMath_Cos(float angle) {
    int phase = (int)(16384.0f + (0.5f + ((65536.0f * angle) / 6.2831855f)));
    return phase_pair((uint16_t)phase).sin;
}
float RhMath_Sin(float angle) {
    int phase = dotr_f2i_sat(0.5f + ((65536.0f * angle) / 6.2831855f));
    return phase_pair((uint16_t)phase).sin;
}
#endif

void dotr_model_root_normal_basis(float *out, const float *position)
{
    for (int col = 0; col < 3; ++col, out += 4, position += 4) {
        const shz_vec3_t axis = shz_vec3_init(position[0], position[1], position[2]);
        /* The zero basis stays zero. Nonzero lighting axes use FSRRA. */
        const shz_vec3_t normal = shz_vec3_scale(shz_vec3_normalize_safe(axis), 1.0f / 32760.0f);
        out[0] = normal.x;
        out[1] = normal.y;
        out[2] = normal.z;
        out[3] = 0.0f;
    }
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif

/* Fixed members keep their existing import ABI. */
static inline __attribute__((always_inline))
float effect_trig(float radians, bool cosine) {
    if (!(__builtin_fabsf(radians) <= 0x1.921fb6p+2f))
        return cosine ? dotr_cosf(radians) : dotr_sinf(radians);
    const shz_sincos_t pair = dotr_phase_pair(radians);
    return cosine ? pair.cos : pair.sin;
}

float dotr_fx_sin(float radians) { return effect_trig(radians, false); }
float dotr_fx_cos(float radians) { return effect_trig(radians, true); }

static inline __attribute__((always_inline))
void transform_batch(void *out, const void *matrix, const void *src, int count, bool word_aligned, bool points)
{
    const unsigned char *columns = matrix;
    const shz_vec4_t x = word_aligned ? load_float_words(columns) : load_vector_bytes(columns);
    const shz_vec4_t y = word_aligned ? load_float_words(columns + 16) : load_vector_bytes(columns + 16);
    const shz_vec4_t z = word_aligned ? load_float_words(columns + 32) : load_vector_bytes(columns + 32);
    const shz_vec4_t w = word_aligned ? load_float_words(columns + 48) : load_vector_bytes(columns + 48);

    const unsigned char *input = src;
    unsigned char *dest = out;
    for (int i = 0; i < count; ++i, input += 16, dest += 16) {
        shz_vec4_t v;
        if (points) {
            const dotr_float_word_t *xyz = (const void *)input;
            if (word_aligned)
                v = shz_vec4_init(xyz[0], xyz[1], xyz[2], 1.0f);
            else {
                float copy[3];
                __builtin_memcpy(copy, input, sizeof(copy));
                v = shz_vec4_init(copy[0], copy[1], copy[2], 1.0f);
            }
        } else
            v = word_aligned ? load_float_words(input) : load_vector_bytes(input);
        shz_vec4_t result = shz_vec4_add(shz_vec4_scale(x, v.x), shz_vec4_scale(y, v.y));
        result = shz_vec4_add(result, shz_vec4_scale(z, v.z));
        result = shz_vec4_add(result, points ? w : shz_vec4_scale(w, v.w));
        if (word_aligned)
            store_float_words(dest, result);
        else
            __builtin_memcpy(dest, &result, sizeof(result));
    }
}

static __attribute__((noinline))
void transform_batch_bytes(void *out, const void *matrix, const void *src, int count)
{
    transform_batch(out, matrix, src, count, false, false);
}

#ifndef DOTR_DC_SHZ_GEOMETRY
static __attribute__((noinline))
void transform_batch_words(void *out, const void *matrix, const void *src, int count)
{
    transform_batch(out, matrix, src, count, true, false);
}
#endif

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
/* GCC 16 at -Os calls memcpy to pass the aligned point by value. */
__attribute__((optimize("O2")))
#endif
void dotr_geom_transform_points(void *out, const void *matrix, const void *src, int count)
{
    if (count <= 0)
        return;
#ifdef DOTR_DC_SHZ_GEOMETRY
    if (count == 1) {
        /* Single particle anchors often have only three readable lanes.
         * Use FIPR directly when aligned, leaving the active XMTRX intact. */
        if (!((uintptr_t)matrix & (_Alignof(shz_mat4x4_t) - 1u)) &&
            !((uintptr_t)src & (_Alignof(float) - 1u))) {
            const dotr_float_word_t *xyz = src;
            shz_vec4_t v = shz_vec4_init(xyz[0], xyz[1], xyz[2], 1.0f);
            store_shz_vector(out, shz_mat4x4_transform_vec4((const shz_mat4x4_t *)matrix, v));
            return;
        }
        float point[4];
        __builtin_memcpy(point,src,3*sizeof(float));
        point[3] = 1.0f;
        dotr_mat4_apply(out, (void *)matrix, point);
    } else
        dotr_geom_draw_points(out, matrix, src, count);
#else
    const uintptr_t addresses = (uintptr_t)out | (uintptr_t)matrix | (uintptr_t)src;
    if ((addresses & (_Alignof(float) - 1u)) == 0)
        transform_batch(out, matrix, src, count, true, true);
    else
        transform_batch(out, matrix, src, count, false, true);
#endif
}

void dotr_geom_transform_batch(void *out, const void *matrix, const void *src, int count)
{
    if (count <= 0)
        return;
#ifdef DOTR_DC_SHZ_GEOMETRY
    if (count == 1)
        dotr_mat4_apply(out, (void *)matrix, (void *)src);
    else
        dotr_geom_draw_vectors(out, matrix, src, count);
#else
    const uintptr_t addresses = (uintptr_t)out | (uintptr_t)matrix | (uintptr_t)src;
    if ((addresses & (_Alignof(float) - 1u)) == 0)
        transform_batch_words(out, matrix, src, count);
    else
        transform_batch_bytes(out, matrix, src, count);
#endif
}

void dotr_camera_pair(float *view, float *pose, float *eye, float *direction, int roll) {
    dotr_camera_pose(pose, eye, direction, roll);
    shz_mat4x4_t saved;
    shz_xmtrx_store_4x4(&saved);
    shz_xmtrx_load_unaligned_4x4(pose);
    shz_xmtrx_invert_rigid();
    shz_xmtrx_store_unaligned_4x4(view);
    shz_xmtrx_load_4x4(&saved);
}

void dotr_geom_transform_current_ftrv(void *out, const void *src, int count) {
    shz_mat4x4_t saved;
    const shz_mat4x4_t *current = (const void *)dotr_geom_current;
    shz_xmtrx_store_4x4(&saved);
    shz_xmtrx_load_4x4(current);

    unsigned char *destination = out;
    const unsigned char *input = src;
    for (int i = 0; i < count; ++i, destination += 16, input += 16) {
        const shz_vec4_t v = load_float_words(input);
        store_float_words(destination, shz_xmtrx_transform_vec4(v));
    }

    shz_xmtrx_load_4x4(&saved);
}

static inline __attribute__((always_inline))
void draw_batch(void *out, const void *matrix, const void *src, int count, bool points) {
    if (count <= 0) return;
    if (((uintptr_t)out | (uintptr_t)matrix | (uintptr_t)src) & 3u) {
        if (points) transform_batch(out, matrix, src, count, false, true);
        else transform_batch_bytes(out, matrix, src, count);
        return;
    }
    shz_mat4x4_t saved;
    shz_xmtrx_store_4x4(&saved);
    shz_xmtrx_load_unaligned_4x4(matrix);
    for (int i = 0; i < count; ++i) {
        const dotr_float_word_t *v = (const void *)((const unsigned char *)src + 16u*i);
        const shz_vec4_t p = shz_vec4_init(v[0], v[1], v[2], points ? 1.0f : v[3]);
        store_float_words((unsigned char *)out + 16u*i, shz_xmtrx_transform_vec4(p));
    }
    shz_xmtrx_load_4x4(&saved);
}

void dotr_geom_draw_vectors(void *out, const void *matrix, const void *src, int count) {
    draw_batch(out, matrix, src, count, false);
}

void dotr_geom_draw_points(void *out, const void *matrix, const void *src, int count) {
    draw_batch(out, matrix, src, count, true);
}

/* Keep the authored midpoint and displacement rounding for all four
 * lanes. The caller's output may overlap any of the input vectors. */
void GGet_TriangleCenter(void *out, void *a, void *b, void *c) {
    const shz_vec4_t midpoint = shz_vec4_scale(
        shz_vec4_add(load_shz_vector(a), load_shz_vector(b)), 0.5f);
    const shz_vec4_t third = shz_vec4_scale(
        shz_vec4_sub(load_shz_vector(c), midpoint), 0.33333334f);
    store_shz_vector(out, shz_vec4_add(third, midpoint));
}

void dotr_mat4_apply(void *out, void *matrix, void *src) {
    /* One-off transforms use register-local FIPR without disturbing XMTRX. */
    shz_mat4x4_t copy;
    if ((uintptr_t)matrix & (_Alignof(shz_mat4x4_t)-1u)) {
        __builtin_memcpy(&copy, matrix, sizeof(copy));
        matrix = &copy;
    }
    store_shz_vector(out, shz_mat4x4_transform_vec4(matrix, load_shz_vector(src)));
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

void dotr_vec4_copy(void *out, void *src) {
    __builtin_memmove(out,src,16);
}

void dotr_mat4_copy(void *out, void *src) {
    __builtin_memmove(out,src,64);
}

void dotr_mat4_multiply(void *out, void *left, void *right) {
    dotr_multiply(out,left,right);
}
