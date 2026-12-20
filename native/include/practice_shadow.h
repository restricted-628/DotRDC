#ifndef DOTR_PRACTICE_SHADOW_H
#define DOTR_PRACTICE_SHADOW_H
#include <dc/sh4zam.h>
#include <stdbool.h>
#include <stdint.h>
#include "dotrdc_math.h"
typedef struct {
    const uint32_t *offsets;
    const uint8_t *rects;
    unsigned frames,rect_count,grid;
    float x,z,dx,dz;
} practice_shadow_t;

static inline bool practice_shadow_open(practice_shadow_t *out,const void *data,size_t bytes,unsigned frames) {
    if(!out||!data||((uintptr_t)data&3)||bytes<32)return false;
    const uint32_t *h=data;const float *f=(const float *)data+4;
    if(h[0]!=0x31444853||!h[1]||h[1]!=frames||h[1]>4096||h[3]!=64||
       bytes<32+(size_t)(h[1]+1)*4||h[2]!=(bytes-32-(size_t)(h[1]+1)*4)/4||
       (bytes-32-(size_t)(h[1]+1)*4)%4)return false;
    for(unsigned i=0;i<4;++i)if(!isfinite(f[i]))return false;
    if(f[2]<=0||f[3]<=0)return false;
    const uint32_t *offsets=h+8;const uint8_t *r=(const uint8_t *)(offsets+h[1]+1);
    if(offsets[0]||offsets[h[1]]!=h[2])return false;
    for(unsigned i=0;i<h[1];++i)if(offsets[i]>offsets[i+1]||offsets[i+1]>h[2])return false;
    for(size_t i=0;i<h[2];++i)if(!r[4*i+2]||!r[4*i+3]||
        (unsigned)r[4*i]+r[4*i+2]>64||(unsigned)r[4*i+1]+r[4*i+3]>64)return false;
    *out=(practice_shadow_t){offsets,r,h[1],h[2],64,f[0],f[1],f[2],f[3]};return true;
}

/* Right composition: view * translation * intrinsic XYZ * scale.
 * Both matrix types have the same 16-float column-major storage. The renderer
 * uses -fno-strict-aliasing; load/store directly without staging copies.
 * Owns XMTRX and leaves the result there. The shadow pass preserves its
 * caller's XMTRX once around all casters. No cache/SQ operations. */
_Static_assert(sizeof(matrix_t)==sizeof(shz_mat4x4_t),"shadow matrix layout");
#if SHZ_BACKEND == SHZ_SH4
_Static_assert(_Alignof(matrix_t)>=_Alignof(shz_mat4x4_t),"shadow matrix alignment");
#endif
static inline void practice_shadow_matrix(matrix_t *out,const matrix_t *view,
                                          float x,float y,float z,float scale,unsigned side) {
#if SHZ_BACKEND == SHZ_SH4
    shz_xmtrx_load_4x4((const shz_mat4x4_t *)view);
#else
    /* Host SIMD can require stricter alignment than the Dreamcast ABI. */
    shz_xmtrx_load_unaligned_4x4((const float *)view);
#endif
    shz_xmtrx_translate(x,y,z);
    /* Source facing is an exact half-turn; retain its native angle units. */
    shz_xmtrx_rotate_y_u16(side?0:0x8000);
    shz_xmtrx_scale(scale,1,scale);
#if SHZ_BACKEND == SHZ_SH4
    shz_xmtrx_store_4x4((shz_mat4x4_t *)out);
#else
    shz_xmtrx_store_unaligned_4x4((float *)out);
#endif
}
#endif
