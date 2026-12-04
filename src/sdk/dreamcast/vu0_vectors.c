/* Scalar SH-4 implementation of full-vector operations. The EE routines
 * load every input quadword before storing, including on in-place calls. */
#include "common.h"
#include "dreamcast/matrix_math.h"

typedef struct { f32 lane[4]; } Vector;
_Static_assert(sizeof(Vector)==16, "four word lanes");

static Vector load_vector(const void *p) {
    Vector v;
    __builtin_memcpy(&v,p,sizeof(v));
    return v;
}

void sceVu0AddVector(void *out, void *lhs, void *rhs) {
    Vector a=load_vector(lhs), b=load_vector(rhs);
    for(int i=0;i<4;++i) a.lane[i]+=b.lane[i];
    __builtin_memcpy(out,&a,sizeof(a));
}

void sceVu0SubVector(void *out, void *lhs, void *rhs) {
    Vector a=load_vector(lhs), b=load_vector(rhs);
    for(int i=0;i<4;++i) a.lane[i]-=b.lane[i];
    __builtin_memcpy(out,&a,sizeof(a));
}

void sceVu0MulVector(void *out, void *lhs, void *rhs) {
    Vector a=load_vector(lhs), b=load_vector(rhs);
    for(int i=0;i<4;++i) a.lane[i]*=b.lane[i];
    __builtin_memcpy(out,&a,sizeof(a));
}

void sceVu0ScaleVector(void *out, void *src, float scale) {
    Vector v=load_vector(src);
    for(int i=0;i<4;++i) v.lane[i]*=scale;
    __builtin_memcpy(out,&v,sizeof(v));
}

void sceVu0CopyVector(void *out, void *src) {
    __builtin_memmove(out,src,16);
}

void sceVu0CopyMatrix(void *out, void *src) {
    __builtin_memmove(out,src,64);
}

void sceVu0ApplyMatrix(void *out, void *matrix, void *src) {
    f32 m[16];
    Vector v=load_vector(src), result;
    __builtin_memcpy(m,matrix,sizeof(m));
    dotr_transform(m,v.lane,result.lane);
    __builtin_memcpy(out,&result,sizeof(result));
}

void sceVu0MulMatrix(void *out, void *left, void *right) {
    dotr_multiply(out,left,right);
}

void sceVu0TransMatrix(void *out, void *src, void *translation) {
    f32 m[16];
    Vector offset=load_vector(translation);
    __builtin_memcpy(m,src,sizeof(m));
    for(int i=0;i<3;++i) m[12+i]+=offset.lane[i];
    __builtin_memcpy(out,m,sizeof(m));
}
