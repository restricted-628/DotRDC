/* Geometry extras: light matrices, scale-rotate-translate (RhGeomEx_*). */

#include "common.h"

#include "dreamcast/geom_state.h"
#include "dreamcast/geom_transform.h"
#include "dreamcast/model_normal.h"
/* Only the extended calls need a saved normal basis. Keep its three
 * columns separate so ordinary pushes only stride over a 4x4 matrix. */
static _Alignas(16) f32 light_basis[16];
static _Alignas(16) f32 normal_stack[DOTR_MATRIX_LEVELS][12];
void RhGeomEx_SetMatrixForPointLight(void) {
    dotr_model_root_normal_basis(light_basis, dotr_geom_current);
}
void RhGeomEx_SetMatrixForStraightLight(void *lights) {
    RhGeomEx_SetMatrixForPointLight();
    RhGeom_MulMatrixRev(0,(s32)lights);
}
void RhGeomEx_GetMatrix(void *out) {
    RhGeom_GetMatrix(out);
    __builtin_memcpy((u8 *)out+64, light_basis,48);
}
void RhGeomEx_PushMatrix(void) {
    __builtin_memcpy(normal_stack[RhGeom_Related], light_basis, sizeof(normal_stack[0]));
    RhGeom_PushMatrix(0);
}
void RhGeomEx_PopMatrix(void) {
    RhGeom_PopMatrix();
    __builtin_memcpy(light_basis, normal_stack[RhGeom_Related], sizeof(normal_stack[0]));
}
void RhGeomEx_ScaleRotXYZTransMatrix(void *scale, void *rot, void *trans) {
    RhGeom_ScaleRotXYZTransMatrix(NULL,NULL,rot,trans);
    if (rot) {
        f32 m[16], normal[12];
        RhGeom_GetRotXYZMatrix(m,rot);
        dotr_geom_transform_batch(normal, light_basis, m, 3);
        __builtin_memcpy(light_basis,normal,48);
    }
    if (scale) RhGeom_ScaleMatrix(NULL,scale);
}
