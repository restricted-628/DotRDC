/* Software image of the current VU matrix; null selects it as destination. */
_Alignas(16) f32 dotr_geom_current[16];
#include "dreamcast/matrix_math.h"
#include "dreamcast/geom_transform.h"
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os", "fp-contract=off")
#endif

void RhGeom_MulMatrix(void *dst, void *src) {
    if (dst) dotr_geom_transform_batch(dst, dst, src, 4);
    else {
        f32 result[16];
        /* The implicit write is deferred until all RHS columns are read.
         * A source may refer to the old current matrix. */
        dotr_geom_transform_batch(result, dotr_geom_current, src, 4);
        __builtin_memcpy(dotr_geom_current, result, sizeof(result));
    }
}
void RhGeom_MulMatrixRev(s32 dst, s32 src) {
    void *d = dst ? (void *)dst : dotr_geom_current;
    dotr_geom_transform_batch(d, (void *)src, d, 4);
}

#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
