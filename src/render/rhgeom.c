/* Geometry: matrices, cameras, screen matrices (RhGeom_*). */

#include "common.h"
#include <stdint.h>
#include "dreamcast/geom_state.h"
#include "dreamcast/geom_transform.h"
#include "dreamcast/native_math.h"
#include "matrix_product.inc"
_Alignas(16) f32 matrixStack[DOTR_MATRIX_LEVELS][16];
s32 RhGeom_Related;

void RhGeom_UnitMatrix(void *out) {
    static const f32 identity[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    __builtin_memcpy(out ? out : dotr_geom_current, identity, sizeof(identity));
}
void RhGeom_SetMatrix(void *p) {
    if (p) __builtin_memcpy(dotr_geom_current, p, 64);
    else RhGeom_UnitMatrix(NULL);
}
void RhGeom_GetMatrix(void *p) { __builtin_memcpy(p, dotr_geom_current, 64); }
void RhGeom_PushMatrix(s32 p) {
    RhGeom_GetMatrix(matrixStack[RhGeom_Related]);
    ++RhGeom_Related;
    if (p) RhGeom_SetMatrix((void *)p);
}
void RhGeom_PopMatrix(void) {
    RhGeom_SetMatrix(matrixStack[--RhGeom_Related]);
}
void RhGeom_MulMatrixVector(void *out, void *mat, void *vec) {
#ifdef DOTR_DC_SHZ_GEOMETRY
    dotr_mat4_apply(out, mat ? mat : dotr_geom_current, vec);
#else
    f32 m[16], v[4], result[4];
    if (!mat)
        mat = dotr_geom_current;
    if (((uintptr_t)mat | (uintptr_t)vec) & (_Alignof(f32) - 1u)) {
        __builtin_memcpy(m, mat, sizeof(m));
        __builtin_memcpy(v, vec, sizeof(v));
        mat = m;
        vec = v;
    }

    /* Resolve all four lanes before storing through a potentially overlapping
       output. Byte-aligned destinations still use the same bounded copy. */
    dotr_transform(mat, vec, result);
    __builtin_memcpy(out, result, sizeof(result));
#endif
}
void RhGeom_MulMatrixVectorArray(void *out, void *mat, void *vec, s32 count) {
    if (count <= 0)
        return;
    const void *matrix = mat ? mat : dotr_geom_current;
    const uintptr_t destination = (uintptr_t)out;
    const uintptr_t columns = (uintptr_t)matrix;
    const int disjoint = destination >= columns ? destination - columns >= 64
        : (u32)count <= (columns - destination) / 16;
    if (disjoint) {
        /* The current matrix is 16-byte aligned. Native card and cursor
         * callers use typed float vectors in batches of four or eight. */
        const uintptr_t vector_addresses = destination | (uintptr_t)vec;
        if (!mat && count >= 4 && (vector_addresses & (_Alignof(float) - 1u)) == 0) {
            dotr_geom_transform_current_ftrv(out, vec, count);
            return;
        }
        dotr_geom_transform_batch(out, matrix, vec, count);
        return;
    }

    /* A store into an explicit matrix or the current software matrix is
     * visible to the next vector on this legacy entry. */
    for (s32 i = 0; i < count; ++i)
        RhGeom_MulMatrixVector((u8 *)out + i*16, mat, (u8 *)vec + i*16);
}

/* Starts the matrix stack. */
s32 RhGeom_Init(void) {
    RhGeom_Related = 0;
    return 1;
}

/* Ends the matrix stack. */
s32 RhGeom_Term(void) {
    return 1;
}

/* Reset the transform stack cursor. */
s32 RhGeom_ResetMatrixStack(void) {
    RhGeom_Related = 0;
    return 1;
}

/* Sets `matrix` to the identity. */
typedef struct Matrix_0020BDE0 {
    f32 m[4][4];
} Matrix_0020BDE0;

/* dst = the inverse of matrix src. */
void RhGeom_InvertMatrix(void *dst, void *src) {
    Matrix_0020BDE0 result;
    f32 det;

    det = ((((Matrix_0020BDE0 *)src)->m[0][0] * ((((((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][1]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][2]) + ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][3])))
            - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][2])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][3])) - ((Matrix_0020BDE0 *)src)->m[0][1] * ((((((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][2]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][3])))
            - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][2])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][3]))) + ((Matrix_0020BDE0 *)src)->m[0][2] * ((((((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][1]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][3])))
            - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][3]))) - ((Matrix_0020BDE0 *)src)->m[0][3] * ((((((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][1]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][2])))
            - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][2]));

    if (det != 0.0f) {
        result.m[0][0] = 1.0 * (((((((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][1]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][2]) + ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][3])))
            - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][2])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][3])) / det);
        result.m[1][0] = -1.0 * (((((((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][2]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][3])))
            - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][2])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][3])) / det);
        result.m[2][0] = 1.0 * (((((((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][1]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][3])))
            - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][3] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][3])) / det);
        result.m[3][0] = -1.0 * (((((((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][1]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][2])))
            - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[1][2] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[1][1] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[1][0] * ((Matrix_0020BDE0 *)src)->m[2][2])) / det);

        result.m[0][1] = -1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[2][1]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[2][2]) + ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[2][3])))
                - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[2][2])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[2][3])) / det);
        result.m[1][1] = 1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[2][2]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[2][3])))
                - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[2][2])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[2][3])) / det);
        result.m[2][1] = -1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[2][1]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[2][3])))
                - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[2][3])) / det);
        result.m[3][1] = 1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[2][0]) + (((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[2][1]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[2][2])))
                - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[2][1])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[2][0])) - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[2][2])) / det);

        result.m[0][2] = 1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][1]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][2]) + ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][3])))
                - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][2])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][1])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][3])) / det);
        result.m[1][2] = -1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][0]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][2]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][3])))
                - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][2])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][0])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][3])) / det);
        result.m[2][2] = 1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][0]) + (((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][1]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][3])))
                - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][1])) - ((Matrix_0020BDE0 *)src)->m[3][3] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][0])) - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][3])) / det);
        result.m[3][2] = -1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][0]) + (((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][1]) + ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][2])))
                - ((Matrix_0020BDE0 *)src)->m[3][0] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][1])) - ((Matrix_0020BDE0 *)src)->m[3][2] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][0])) - ((Matrix_0020BDE0 *)src)->m[3][1] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][2])) / det);

        result.m[0][3] = -1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[2][2] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][1]) + (((Matrix_0020BDE0 *)src)->m[2][3] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][2]) + ((Matrix_0020BDE0 *)src)->m[2][1] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][3])))
                - ((Matrix_0020BDE0 *)src)->m[2][1] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][2])) - ((Matrix_0020BDE0 *)src)->m[2][3] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][1])) - ((Matrix_0020BDE0 *)src)->m[2][2] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][3])) / det);
        result.m[1][3] = 1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[2][2] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][0]) + (((Matrix_0020BDE0 *)src)->m[2][3] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][2]) + ((Matrix_0020BDE0 *)src)->m[2][0] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][3])))
                - ((Matrix_0020BDE0 *)src)->m[2][0] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][2])) - ((Matrix_0020BDE0 *)src)->m[2][3] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][0])) - ((Matrix_0020BDE0 *)src)->m[2][2] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][3])) / det);
        result.m[2][3] = -1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[2][1] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][0]) + (((Matrix_0020BDE0 *)src)->m[2][3] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][1]) + ((Matrix_0020BDE0 *)src)->m[2][0] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][3])))
                - ((Matrix_0020BDE0 *)src)->m[2][0] * (((Matrix_0020BDE0 *)src)->m[0][3] * ((Matrix_0020BDE0 *)src)->m[1][1])) - ((Matrix_0020BDE0 *)src)->m[2][3] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][0])) - ((Matrix_0020BDE0 *)src)->m[2][1] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][3])) / det);
        result.m[3][3] = 1.0 * (
            ((((((Matrix_0020BDE0 *)src)->m[2][1] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][0]) + (((Matrix_0020BDE0 *)src)->m[2][2] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][1]) + ((Matrix_0020BDE0 *)src)->m[2][0] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][2])))
                - ((Matrix_0020BDE0 *)src)->m[2][0] * (((Matrix_0020BDE0 *)src)->m[0][2] * ((Matrix_0020BDE0 *)src)->m[1][1])) - ((Matrix_0020BDE0 *)src)->m[2][2] * (((Matrix_0020BDE0 *)src)->m[0][1] * ((Matrix_0020BDE0 *)src)->m[1][0])) - ((Matrix_0020BDE0 *)src)->m[2][1] * (((Matrix_0020BDE0 *)src)->m[0][0] * ((Matrix_0020BDE0 *)src)->m[1][2])) / det);

        *(Matrix_0020BDE0 *)dst = result;
    }
}

/* The rotation matrix for angles src (x, y, z) into dst. */
void RhGeom_GetRotXYZMatrix(void *dst, void *src) {
    f32 *matrix = dst;
    s32 *angles = src;
    f32 cx;
    f32 sx;
    f32 cy;
    f32 sy;
    f32 cz;
    f32 sz;

#if defined(__sh__)
    dotr_geom_sincos_t phase[3];
    dotr_geom_sincos_xyz(phase, angles);
    cx = phase[0].cos;
    sx = phase[0].sin;
    cy = phase[1].cos;
    sy = phase[1].sin;
    cz = phase[2].cos;
    sz = phase[2].sin;
#else
    cx = RhMath_CosI(angles[0]);
    sx = RhMath_SinI(angles[0]);
    cy = RhMath_CosI(angles[1]);
    sy = RhMath_SinI(angles[1]);
    cz = RhMath_CosI(angles[2]);
    sz = RhMath_SinI(angles[2]);
#endif
    matrix[0] = cy * cz;
    matrix[4] = cz * (sx * sy) - cx * sz;
    matrix[8] = cz * (cx * sy) + sx * sz;
    matrix[1] = cy * sz;
    matrix[5] = sz * (sx * sy) + cx * cz;
    matrix[9] = sz * (cx * sy) - sx * cz;
    matrix[2] = -sy;
    matrix[6] = sx * cy;
    matrix[10] = cx * cy;
    matrix[3] = 0.0f;
    matrix[7] = 0.0f;
    matrix[11] = 0.0f;
    matrix[12] = 0.0f;
    matrix[13] = 0.0f;
    matrix[14] = 0.0f;
    matrix[15] = 1.0f;
}

typedef struct Vec4_0020C750 {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Vec4_0020C750;

/* The rotation matrix turning around vector `axis` by `angle` into `dst`. */
void RhGeom_GetRotVectorMatrix(void *dst, void *axis, s32 angle) {
    f32 *m = dst;
    Vec4_0020C750 v;
    f32 c;
    f32 s;
    f32 t;

    v = *(Vec4_0020C750 *)axis;
    c = RhMath_CosI(angle);
    t = 1.0f - c;
    s = RhMath_SinI(angle);
    RhGeom_NormalizeVector(&v.x);
    m[0] = c + t * (v.x * v.x);
    m[4] = t * (v.x * v.y) - v.z * s;
    m[8] = t * (v.x * v.z) + v.y * s;
    m[1] = t * (v.x * v.y) + v.z * s;
    m[5] = c + t * (v.y * v.y);
    m[9] = t * (v.y * v.z) - v.x * s;
    m[2] = t * (v.x * v.z) - v.y * s;
    m[6] = t * (v.y * v.z) + v.x * s;
    m[10] = c + t * (v.z * v.z);
    m[12] = 0.0f;
    m[13] = 0.0f;
    m[14] = 0.0f;
    m[3] = 0.0f;
    m[7] = 0.0f;
    m[11] = 0.0f;
    m[15] = 1.0f;
}

typedef struct {
    f32 rotation[12];
    f32 translation[3];
} Matrix_0020C8F0;

/* The translation matrix for `pos` into `dst`. */
void RhGeom_GetTransMatrix(void *dst, f32 *pos) {
    Matrix_0020C8F0 *matrix = dst;

    RhGeom_UnitMatrix(dst);
    matrix->translation[0] = pos[0];
    matrix->translation[1] = pos[1];
    matrix->translation[2] = pos[2];
}

typedef struct {
    f32 m[3][4];
    f32 t[3];
} Matrix_0020C940;

/* The matrix scale x rotation x translation from p1 (scale), p2 (angles), p3 (position) into `dst`. */
void RhGeom_GetScaleRotXYZTransMatrix(void *dst, void *p1, void *p2, void *p3) {
    Matrix_0020C940 *mtx = dst;
    f32 *arg1 = p1;
    s32 *arg2 = p2;
    f32 *arg3 = p3;
    f32 cx;
    f32 sx;
    f32 cy;
    f32 sy;
    f32 cz;
    f32 sz;

    RhGeom_UnitMatrix(dst);
    if (arg3 != NULL) {
        mtx->t[0] = arg3[0];
        mtx->t[1] = arg3[1];
        mtx->t[2] = arg3[2];
    }
    if (arg2 != NULL) {
        cx = RhMath_CosI(arg2[0]);
        sx = RhMath_SinI(arg2[0]);
        cy = RhMath_CosI(arg2[1]);
        sy = RhMath_SinI(arg2[1]);
        cz = RhMath_CosI(arg2[2]);
        sz = RhMath_SinI(arg2[2]);
        mtx->m[0][0] = cy * cz;
        mtx->m[1][0] = sx * sy * cz - cx * sz;
        mtx->m[2][0] = cx * sy * cz + sx * sz;
        mtx->m[0][1] = cy * sz;
        mtx->m[1][1] = sx * sy * sz + cx * cz;
        mtx->m[2][1] = cx * sy * sz - sx * cz;
        mtx->m[0][2] = -sy;
        mtx->m[1][2] = sx * cy;
        mtx->m[2][2] = cx * cy;
    }
    if (arg1 != NULL) {
        mtx->m[0][0] *= arg1[0];
        mtx->m[0][1] *= arg1[0];
        mtx->m[0][2] *= arg1[0];
        mtx->m[1][0] *= arg1[1];
        mtx->m[1][1] *= arg1[1];
        mtx->m[1][2] *= arg1[1];
        mtx->m[2][0] *= arg1[2];
        mtx->m[2][1] *= arg1[2];
        mtx->m[2][2] *= arg1[2];
    }
}

/* Scales matrix `matrix` by `scaleIn` (x, y, z). */
void RhGeom_ScaleMatrix(void *matrix, void *scaleIn) {
    f32 m[4][4];
    register f32 *scale = scaleIn;

    if (matrix == NULL) {
        for (int c=0;c<3;++c) for (int r=0;r<4;++r)
            dotr_geom_current[c*4+r] *= scale[c];
    } else {
        RhGeom_UnitMatrix(m);
        m[0][0] = scale[0];
        m[1][1] = scale[1];
        m[2][2] = scale[2];
        RhGeom_MulMatrix(matrix, m);
    }
}

/* Rotates matrix `matrixIn` by angles `rot` (x, y, z). */
void RhGeom_RotXYZMatrix(s32 matrixIn, u32 *rot) {
    extern void RhGeom_GetRotXYZMatrix();
    f32 matrix[4][4];

    RhGeom_GetRotXYZMatrix(matrix, rot);
    RhGeom_MulMatrix((void *)matrixIn, matrix);
}

/* Rotates matrix `matrixIn` around a vector. */
void RhGeom_RotVectorMatrix(s32 matrixIn, void *axis, s32 angle) {
    f32 m[16];
    RhGeom_GetRotVectorMatrix(m, axis, angle);
    RhGeom_MulMatrix((void *)matrixIn, m);
}

/* dst = dst x scale x rotation x translation. */
/* Apply translate, rotate (X, Y, Z angles) and scale to the current matrix,
   or with a destination matrix build the transform there (RhGeom_GetScaleRotXYZTransMatrix) and multiply. */
void RhGeom_ScaleRotXYZTransMatrix(void *dst, register f32 *scale, s32 *rot, register f32 *trans) {
    f32 m[16], v[4], result[4];
    if (dst) {
        RhGeom_GetScaleRotXYZTransMatrix(m,scale,rot,trans);
        RhGeom_MulMatrix(dst,m);
        return;
    }
    if (trans) {
        for (int i=0;i<3;++i) v[i]=trans[i];
        v[3]=1.0f;
        dotr_transform(dotr_geom_current,v,result);
        __builtin_memcpy(dotr_geom_current+12,result,16);
    }
    if (rot) {
        f32 basis[12];
        RhGeom_GetRotXYZMatrix(m,rot);
#ifdef DOTR_DC_SHZ_GEOMETRY
        dotr_geom_draw_vectors(basis,dotr_geom_current,m,3);
#else
        for(int i=0;i<3;++i) dotr_transform(dotr_geom_current,m+4*i,basis+4*i);
#endif
        __builtin_memcpy(dotr_geom_current,basis,48);
    }
    if (scale)
        for (int c=0;c<3;++c) for(int r=0;r<3;++r) dotr_geom_current[4*c+r]*=scale[c];
}

#ifndef DOTR_DC_SHZ_GEOMETRY
/* The native geometry provider lives beside the SH4ZAM matrix entries;
 * the recovered common header redeclares libc with incompatible types. */
void RhGeom_NormalizeVector(void *storage) {
    f32 vec[3];
    __builtin_memcpy(vec, storage, sizeof(vec));
    f32 length;

    length = func_001A6C60(vec[0] * vec[0] + vec[1] * vec[1] + vec[2] * vec[2]);
    vec[0] /= length;
    vec[1] /= length;
    vec[2] /= length;
    __builtin_memcpy(storage, vec, sizeof(vec));
}

/* The length of `vec`. */
#include "rhgeom_vector_length.inc"

/* The distance between points a and b. */
f32 RhGeom_GetPointsDistance(f32 *a, f32 *b) {
    f32 x = a[0] - b[0];
    f32 y = a[1] - b[1];
    f32 z = a[2] - b[2];

    return func_001A6C60(x * x + y * y + z * z);
}

/* out = a x b (cross product). */
void RhGeom_OuterProduct(f32 *out, f32 *a, f32 *b) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
    out[3] = a[3];
}

/* a . b (dot product). */
f32 RhGeom_InnerProduct(f32 *a, f32 *b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
#endif

/* Blends two angles (the shorter way round) with weights weight0 and weight1. */
s64 RhGeom_RotationInterpolate(s32 from, s32 to, f32 weight0, f32 weight1) {
    s32 end = to & 0xFFFF;
    s32 start = from & 0xFFFF;
    s32 delta = end - start;

    if (delta > 0x8000) {
        end -= 0x10000;
    } else if (delta < -0x8000) {
        end += 0x10000;
    }

    return func_001A22C0((f32)start * weight0 + (f32)end * weight1 + 0.5f);
}

/* Blends two rotations (x, y, z) with weights weight0 and weight1 into `out`. */
void RhGeom_RoationComplexInterpolate(s32 *out, s32 *from, s32 *to, f32 weight0, f32 weight1) {
    s32 end[2][3];
    s32 diff[2][3];
    s32 start[3];
    f32 sinX;
    f32 cosX;
    f32 sinZ;
    f32 cosZ;
    f32 cosY;
    f32 cosY2;
    s32 d;
    s32 pick;

    start[0] = (from[0] & 0xFFFF) << 4;
    start[1] = (from[1] & 0xFFFF) << 4;
    start[2] = (from[2] & 0xFFFF) << 4;
    end[0][0] = (to[0] & 0xFFFF) << 4;
    end[0][1] = (to[1] & 0xFFFF) << 4;
    end[0][2] = (to[2] & 0xFFFF) << 4;
    sinX = RhMath_SinI(to[0]);
    cosX = RhMath_CosI(to[0]);
    sinZ = RhMath_SinI(to[2]);
    cosZ = RhMath_CosI(to[2]);
    cosY = RhMath_CosI(to[1]);
    end[1][1] = (0x80000 - end[0][1]) & 0xFFFFF;
    cosY2 = RhMath_CosI(end[1][1] >> 4);
    end[1][0] = ((s32)(65536.0f * (func_001A6C18(sinX * cosY / cosY2, cosX * cosY / cosY2) / 6.2831855f)) & 0xFFFF) << 4;
    end[1][2] = ((s32)(65536.0f * (func_001A6C18(cosY * sinZ / cosY2, cosY * cosZ / cosY2) / 6.2831855f)) & 0xFFFF) << 4;
    {
        s32 i;
        s32 j;

        for (i = 0; i < 2; i++) {
            for (j = 0; j < 3; j++) {
                d = end[i][j] - start[j];
                if (d > 0x80000) {
                    end[i][j] -= 0x100000;
                    diff[i][j] = 0x100000 - d;
                } else if (d < -0x80000) {
                    end[i][j] += 0x100000;
                    diff[i][j] = d + 0x100000;
                } else if (d < 0) {
                    diff[i][j] = -d;
                } else {
                    diff[i][j] = d;
                }
            }
        }
    }
    pick = (diff[0][0] + diff[0][1] + diff[0][2] > diff[1][0] + diff[1][1] + diff[1][2]) ? 1 : 0;
    out[0] = (((s32)(start[0] * weight0 + end[pick][0] * weight1) & 0xFFFFF) + 8) >> 4;
    out[1] = (((s32)(start[1] * weight0 + end[pick][1] * weight1) & 0xFFFFF) + 8) >> 4;
    out[2] = (((s32)(start[2] * weight0 + end[pick][2] * weight1) & 0xFFFFF) + 8) >> 4;
}


typedef union Angles_0020D5E0 {
    s32 a[4];
    dotr_quadword q;
} Angles_0020D5E0;

typedef union Matrix_0020D5E0 {
    f32 m[4][4];
    dotr_quadword q[4];
} Matrix_0020D5E0;

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif

/* Scales a vector to length 1. */
static inline void normalize_0020D5E0(f32 *dest, f32 *src) {
    f32 length;

    length = func_001A6C60(src[0] * src[0] + src[1] * src[1] + src[2] * src[2]);
    dest[0] = src[0] / length;
    dest[1] = src[1] / length;
    dest[2] = src[2] / length;
}

/* The camera matrix for a camera at `eye` looking at `target`, rolled by `roll`, into `out`. */
void dotr_camera_pose(f32 *out, f32 *eye, f32 *target, s32 roll) {
    Angles_0020D5E0 angles;
    Matrix_0020D5E0 matrix;

    /* At the pole the world-up cross product is zero. Use the limiting
     * +Z meridian so the camera keeps an orthonormal basis before roll. */
    const f32 x = target[0], y = target[1];
    const f32 z = (!x && !y && !target[2]) ? 1.f : target[2];
    f32 right[3] = {z, 0.0f, -x};
    f32 up[3] = {-y*x, x*x + z*z, -y*z};
    f32 forward[3] = {x, y, z};
    if(!x && !z) {
        right[0] = 1.f;
        up[2] = -y;
    }
    normalize_0020D5E0(right, right);
    normalize_0020D5E0(up, up);
    normalize_0020D5E0(forward, forward);
    for (int i = 0; i < 3; ++i) {
        out[i] = -right[i];
        out[4+i] = -up[i];
        out[8+i] = forward[i];
    }
    out[3] = out[7] = out[11] = 0.0f;
    out[12] = eye[0];
    out[13] = eye[1];
    out[14] = eye[2];
    out[15] = 1.0f;
    angles.a[0] = 0;
    angles.a[1] = 0;
    angles.a[2] = roll;
    if(!roll)
        return;
    RhGeom_GetRotXYZMatrix(&matrix, angles.a);
    RhGeom_MulMatrix(out, &matrix);
}

/* Keep the game's ordered inverse for cameras feeding game logic. */
void RhGeom_CreateCameraMatrix2(f32 *out, f32 *eye, f32 *target, s32 roll) {
    dotr_camera_pose(out, eye, target, roll);
    RhGeom_InvertMatrix(out, out);
}
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

/* The projection matrix for the screen distance, aspect, clip and screen offsets into `out`. */
void RhGeom_GetScreenMatrix(f32 *out, f32 fparg0, f32 fparg1, f32 fparg2, f32 fparg3, f32 fparg4, f32 fparg5, f32 fparg6, f32 fparg7, f32 arg_sp0) {
    extern void RhGeom_UnitMatrix(void *);
    f32 matrix[16];

    RhGeom_UnitMatrix(matrix);
    matrix[0] = fparg0;
    matrix[5] = fparg0;
    matrix[10] = 0.0f;
    matrix[15] = 0.0f;
    matrix[14] = 1.0f;
    matrix[11] = 1.0f;
    RhGeom_UnitMatrix(out);
    out[0] = fparg1;
    out[5] = fparg2;
    out[10] = (arg_sp0 * fparg7 * (-fparg5 + fparg6)) / (-fparg7 + arg_sp0);
    out[12] = fparg3;
    out[13] = fparg4;
    out[14] = (-fparg6 * fparg7 + fparg5 * arg_sp0) / (-fparg7 + arg_sp0);
    RhGeom_MulMatrix(out, matrix);
}
