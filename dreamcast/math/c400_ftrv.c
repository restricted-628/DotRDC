#include "dreamcast/c400_ftrv.h"
#include <sh4zam/shz_xmtrx.h>
#include <sh4zam/shz_vector.h>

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

static inline int16_t gs_signed_xy(float v)
{
    return (int16_t)((int32_t)(((uint32_t)(int32_t)v + 0x800u) & 0xfffu) - 0x800);
}

/* C400 builds an identity matrix followed by a rotation about the Z axis.
 * Only packed XY crosses the campaign draw seam. Keep the source offset-add
 * before its multiply. Each pair of corners shares one rounded product.
 */
void dotr_c400_pack_xy(dotr_c400_quad_t *quad, const float matrix[4][4],
                    float half, float center_x, float center_y)
{
    const shz_vec2_t col_x = shz_vec2_init(matrix[0][0], matrix[0][1]);
    const shz_vec2_t col_y = shz_vec2_init(matrix[1][0], matrix[1][1]);
    const shz_vec2_t left = shz_vec2_scale(col_x, center_x + -half);
    const shz_vec2_t right = shz_vec2_scale(col_x, center_x + half);
    const shz_vec2_t top = shz_vec2_scale(col_y, center_y + -half);
    const shz_vec2_t bottom = shz_vec2_scale(col_y, center_y + half);
    const shz_vec2_t xy[4] = {
        shz_vec2_add(left, top), shz_vec2_add(right, top),
        shz_vec2_add(left, bottom), shz_vec2_add(right, bottom),
    };
    for (unsigned i = 0; i < 4; ++i) {
        quad->x[i] = gs_signed_xy(xy[i].x);
        quad->y[i] = gs_signed_xy(xy[i].y);
    }
}
