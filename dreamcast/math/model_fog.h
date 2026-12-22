#ifndef DOTR_MODEL_FOG_H
#define DOTR_MODEL_FOG_H

#include "model_strip.h"
#include <sh4zam/shz_scalar.h>

/* Keep the packed vertex loop free of a call and a temporary fog spill.
 * The standalone entry uses this same formula and clamp order. */
static inline __attribute__((always_inline))
uint8_t dotr_model_fog_inline(const dotr_model_fog_t *fog, float depth, float world_y)
{
    float depth_fog = shz_fminf(255.0f, fog->depth_offset - depth * fog->depth_slope);
    float height_fog = shz_fminf(0.0f, fog->height_offset - world_y * fog->height_slope);

    return (uint8_t)shz_fmaxf(0.0f, depth_fog + height_fog);
}

#endif
