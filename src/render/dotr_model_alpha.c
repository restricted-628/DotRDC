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

dotr_model_alpha_view_t dotr_model_alpha_from_view(const dotr_model_view_t *view, int depth_fog)
{
    return dotr_model_alpha_view(view->far_depth, view->base_fog.depth[0],
                                 view->base_fog.depth[1], depth_fog, 0.0f, 0.0f);
}

void dotr_model_alpha_accumulate(float sum[4], const float position[4],
                                  const float local_to_screen[16], uint16_t weight)
{
    float xyzw[4];
    dotr_transform(local_to_screen, position, xyzw);
    const shz_vec4_t projected = shz_vec4_init(xyzw[0], xyzw[1], xyzw[2], xyzw[3]);
    const shz_vec4_t total = shz_vec4_init(sum[0], sum[1], sum[2], sum[3]);
    const shz_vec4_t next = shz_vec4_add(total, shz_vec4_scale(projected, weight * (1.0f / 4096.0f)));
    sum[0] = next.x;
    sum[1] = next.y;
    sum[2] = next.z;
    sum[3] = next.w;
}

uint32_t dotr_model_alpha_color(const dotr_model_material_record_t *material)
{
    const shz_vec3_t ambient = shz_vec3_init(material->ambient[0], material->ambient[1], material->ambient[2]);
    const shz_vec3_t diffuse = shz_vec3_init(material->diffuse[0], material->diffuse[1], material->diffuse[2]);
    const shz_vec3_t rgb = shz_vec3_add(shz_vec3_scale(diffuse, 0.5f), ambient);
    const uint32_t r = (uint32_t)rgb.x & 0xff;
    const uint32_t g = (uint32_t)rgb.y & 0xff;
    const uint32_t b = (uint32_t)rgb.z & 0xff;
    return r | (g << 8) | (b << 16) | ((uint32_t)material->alpha << 24);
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
