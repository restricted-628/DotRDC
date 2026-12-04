#include "dreamcast/c400_ftrv.h"
#include <sh4zam/shz_xmtrx.h>

#if SHZ_BACKEND != SHZ_SH4
#error "The C400 FTRV overlay requires the native SH-4 backend"
#endif

/* Pack one quad locally. The matrix is 8-byte aligned and the render
 * callback may use XMTRX as soon as this function returns. */
typedef struct __attribute__((may_alias)) {
    float x, y, z, w;
} c400_ftrv_vec4_t;

void dotr_c400_transform_quad(void *corners, const void *matrix, const void *delta) {
    c400_ftrv_vec4_t *quad = corners;
    const c400_ftrv_vec4_t *offset = delta;
    shz_mat4x4_t saved;
    const shz_mat4x4_t *transform = (const void *)matrix;
    shz_xmtrx_store_4x4(&saved);
    shz_xmtrx_load_4x4(transform);
    const shz_vec4_t displacement = shz_vec4_init(offset->x, offset->y, offset->z, offset->w);

    for (int i = 0; i < 4; ++i) {
        const shz_vec4_t corner = shz_vec4_init(quad[i].x, quad[i].y, quad[i].z, quad[i].w);
        const shz_vec4_t translated = shz_vec4_add(corner, displacement);
        const shz_vec4_t result = shz_xmtrx_transform_vec4(translated);
        quad[i] = (c400_ftrv_vec4_t){result.x, result.y, result.z, result.w};
    }
    shz_xmtrx_load_4x4(&saved);
}
