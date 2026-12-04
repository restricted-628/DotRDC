#ifndef DOTR_MODEL_RASTER_H
#define DOTR_MODEL_RASTER_H

#include <stdbool.h>

typedef struct {
    float lateral_scale;
    float near_z;
    float far_z;
} dotr_model_clip_t;

typedef struct {
    float height_slope;
    float height_offset;
    float depth_slope;
    float depth_offset;
} dotr_model_fog_t;

typedef struct {
    float depth[2];
    float height[2];
} dotr_model_fog_ranges_t;

typedef struct {
    float slope, offset;
} dotr_model_fog_pair_t;

static inline dotr_model_clip_t dotr_model_prepare_clip(float focal_distance,
                                                        float near_z, float far_z)
{
    return (dotr_model_clip_t) {
        .lateral_scale = 645.0f / (2.0f * focal_distance),
        .near_z = 0.01f + near_z,
        .far_z = far_z - 0.01f,
    };
}

static inline dotr_model_fog_pair_t dotr_model_fog_pair(float span, float endpoint)
{
    const float slope = 255.0f / span;
    return (dotr_model_fog_pair_t) {slope, endpoint * slope};
}

/* VU1 fog coefficients. A disabled depth rail produces full vertex
 * color and a disabled height rail contributes zero. Ranges are raw
 * view defaults or the values selected by the game light/fog set.
 * The transparent CPU path has its own coefficient order. */
static inline bool dotr_model_prepare_fog(dotr_model_fog_t *out,
                                         const float depth_range[2],
                                         const float height_range[2],
                                         bool depth, bool height)
{
    dotr_model_fog_pair_t z = {0.0f, 255.0f};
    dotr_model_fog_pair_t y = {0.0f, 0.0f};
    if (depth) {
        const float span = depth_range[1] - depth_range[0];
        if (!__builtin_isfinite(span) || span == 0.0f)
            return false;
        z = dotr_model_fog_pair(span, depth_range[1]);
        if (!__builtin_isfinite(z.slope) || !__builtin_isfinite(z.offset))
            return false;
    }
    if (height) {
        const float span = height_range[1] - height_range[0];
        if (!__builtin_isfinite(span) || span == 0.0f)
            return false;
        y = dotr_model_fog_pair(span, height_range[0]);
        if (!__builtin_isfinite(y.slope) || !__builtin_isfinite(y.offset))
            return false;
    }
    *out = (dotr_model_fog_t) {
        .height_slope = y.slope,
        .height_offset = y.offset,
        .depth_slope = z.slope,
        .depth_offset = z.offset,
    };
    return true;
}

#endif
