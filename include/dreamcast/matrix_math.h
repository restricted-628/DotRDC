#ifndef DOTR_MATRIX_MATH_H
#define DOTR_MATRIX_MATH_H
#ifdef DOTR_DC_SHZ_GEOMETRY
#include "dreamcast/geom_transform.h"
#include "dreamcast/native_math.h"
#endif

static inline void dotr_transform(const float *m, const float *v, float *out) {
#ifdef DOTR_DC_SHZ_GEOMETRY
    dotr_mat4_apply(out, (void *)m, (void *)v);
#else
    for (int r=0; r<4; ++r)
        out[r] = ((m[r]*v[0] + m[r+4]*v[1]) + m[r+8]*v[2]) + m[r+12]*v[3];
#endif
}
static inline void dotr_multiply(void *out, const void *lhs, const void *rhs) {
#ifdef DOTR_DC_SHZ_GEOMETRY
    dotr_geom_draw_vectors(out, lhs, rhs, 4);
#else
    /* The original explicit path keeps the left operand in four registers.
     * Each right column is loaded immediately before the corresponding store. */
    float a[16], column[4], result[4];
    __builtin_memcpy(a,lhs,64);
    for (int c=0;c<4;++c) {
        __builtin_memcpy(column,(const unsigned char *)rhs+16*c,sizeof(column));
        dotr_transform(a,column,result);
        __builtin_memcpy((unsigned char *)out+16*c,result,sizeof(result));
    }
#endif
}

#endif
