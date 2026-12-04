#ifdef DOTR_DREAMCAST
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#include "dreamcast/model_alpha.h"

#include "dreamcast/matrix_math.h"
#include <sh4zam/shz_vector.h>

dotr_model_alpha_view_t dotr_model_alpha_view(float far_depth, float fog_near,
                                               float fog_far, int with_fog,
                                               float origin_x, float origin_y)
{
    dotr_model_alpha_view_t view = {far_depth, 255.0f, 0.0f, origin_x, origin_y};
    if (with_fog) {
        const float span = fog_far - fog_near;
        view.fog_offset = 255.0f * fog_far / span;
        view.fog_slope = 255.0f / span;
    }
    return view;
}

void dotr_model_alpha_accumulate(float sum[4], const float position[4],
                                  const float local_to_screen[16], uint16_t weight)
{
    shz_vec4_t projected, total;
    float xyzw[4];
    dotr_transform(local_to_screen, position, xyzw);
    __builtin_memcpy(&projected, xyzw, sizeof(projected));
    __builtin_memcpy(&total, sum, sizeof(total));
    total = shz_vec4_add(total, shz_vec4_scale(projected, (int)weight * (1.0f / 4096.0f)));
    __builtin_memcpy(sum, &total, sizeof(total));
}

int dotr_model_alpha_finish(dotr_model_alpha_vertex_t *out, const dotr_model_alpha_view_t *view,
                             float projected[4], int raw_u, int raw_v)
{
    const float w = projected[3];
    const float q = 1.0f / w;
    for (int i = 0; i < 3; ++i)
        projected[i] *= q;
    if (!(w >= 1.0f && w < view->far_depth))
        return 0;
    const float x = projected[0] + view->gs_origin_x;
    const float y = projected[1] + view->gs_origin_y;
    if (!(x > 1.0f && x < 4095.0f && y > 1.0f && y < 4095.0f))
        return 0;

    const float z = projected[2];
    if (!(z > -1.0f && z < 0x1p32f))
        return 0;
    const uint32_t depth = z < 0x1p31f ? (uint32_t)(int)z
                                       : (uint32_t)(int)(z - 0x1p31f) | 0x80000000u;
    const float fog = view->fog_offset - view->fog_slope * w;
    const dotr_model_alpha_vertex_t result = {
        .xy = {(uint16_t)(int)(16.0f * x), (uint16_t)(int)(16.0f * y)},
        .depth = depth & 0x00ffffffu,
        .fog = fog <= 0.0f ? 0 : !(fog < 255.0f) ? 255 : (uint8_t)(int)fog,
        .s = (float)raw_u / w / 4096.0f,
        .t = (float)raw_v / w / 4096.0f,
        .q = q,
    };
    *out = result;
    return 1;
}
#endif
