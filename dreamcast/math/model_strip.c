#include "model_strip.h"

#include <sh4zam/shz_scalar.h>

bool dotr_model_clip_reject(const dotr_model_clip_t *clip,
                           const float view_xyz[3], float projected_w)
{
    float side = shz_fabsf(clip->lateral_scale * projected_w);

    return view_xyz[2] < clip->near_z || view_xyz[2] > clip->far_z ||
           shz_fabsf(view_xyz[0]) > side || shz_fabsf(view_xyz[1]) > side;
}

bool dotr_model_strip_admitted(bool first, bool second, bool third)
{
    return !(first || second || third);
}

uint8_t dotr_model_fog_byte(const dotr_model_fog_t *fog, float depth, float world_y)
{
    float depth_fog = shz_fminf(255.0f, fog->depth_offset - depth * fog->depth_slope);
    float height_fog = shz_fminf(0.0f, fog->height_offset - world_y * fog->height_slope);

    return (uint8_t)shz_fmaxf(0.0f, depth_fog + height_fog);
}
