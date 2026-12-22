#include "dreamcast/c401_ribbon_ftrv.h"

#include <sh4zam/shz_xmtrx.h>

#if SHZ_BACKEND != SHZ_SH4
#error "C401 ribbon projection requires the native SH-4 backend"
#endif

_Static_assert(sizeof(dotr_c401_ribbon_vertex_t) == 16, "one XYZW slot per vertex");

void dotr_c401_project_ribbon(dotr_c401_ribbon_vertex_t *vertices, unsigned count,
                              const float matrix[4][4]) {
    shz_mat4x4_t saved;
    shz_xmtrx_store_4x4(&saved);
    shz_xmtrx_load_4x4((const void *)matrix);
    for (unsigned i = 0; i < count; ++i) {
        dotr_c401_ribbon_vertex_t *vertex = &vertices[i];
        const float *p = vertex->position;
        const shz_vec4_t mapped = shz_xmtrx_transform_vec4(shz_vec4_init(p[0], p[1], p[2], p[3]));
        /* Keep the original accumulation for W. It controls both the
           texture reciprocal and the integer ordering depth. */
        const float w = ((matrix[0][3] * p[0] + matrix[1][3] * p[1]) +
                          matrix[2][3] * p[2]) + matrix[3][3] * p[3];
        const float q = 1.0f / w;
        const float x = mapped.x * q;
        const float y = mapped.y * q;
        const float z = mapped.z * q;
        if (z >= 1.0f && z <= 16777215.0f &&
                x >= 0.0f && x <= 4095.0f && y >= 0.0f && y <= 4095.0f) {
            vertex->screen.w = w;
            vertex->screen.q = q;
            vertex->screen.x = (int)(16.0f * x);
            vertex->screen.y = (int)(16.0f * y);
            vertex->screen.z = (int)z;
        } else {
            vertex->screen.z = 0;
        }
    }
    shz_xmtrx_load_4x4(&saved);
}
