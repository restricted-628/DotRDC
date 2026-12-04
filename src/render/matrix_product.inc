/* Software image of the current VU matrix; null selects it as destination. */
_Alignas(16) f32 dotr_geom_current[16];
#include "dreamcast/matrix_math.h"
void RhGeom_MulMatrix(void *dst, void *src) {
    if (dst) dotr_multiply(dst,dst,src);
    else {
        f32 result[16];
        dotr_multiply(result,dotr_geom_current,src);
        __builtin_memcpy(dotr_geom_current,result,sizeof(result));
    }
}
void RhGeom_MulMatrixRev(s32 dst, s32 src) {
    void *d = dst ? (void *)dst : dotr_geom_current;
    dotr_multiply(d,(void *)src,d);
}
