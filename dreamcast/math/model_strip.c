#include "model_fog.h"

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
    return dotr_model_fog_inline(fog, depth, world_y);
}
