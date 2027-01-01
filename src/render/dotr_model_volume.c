#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#include "dreamcast/model_volume.h"

/* Return negative for an outside plane and positive for an intersection.
 * The authored signed tangent tests differ on opposite sides of the plane. */
static int sphere_side(float d, float plane_squared, float radius_squared)
{
    const float distance_squared = (d * d) / plane_squared;
    if (d < 0.0f)
        return distance_squared >= radius_squared ? -1 : 1;
    return distance_squared <= radius_squared;
}

int dotr_model_volume_sphere(const dotr_model_volume_t *volume, const float view_center[3],
                             float radius)
{
    enum { viewport = DOTR_MODEL_VOLUME_VIEWPORT, guard = DOTR_MODEL_VOLUME_GUARD };
    int flags = 0;
    const float z = view_center[2];
    if (volume->near_depth > z + radius)
        return guard;
    if (volume->near_depth > z - radius)
        flags = guard;
    if (volume->far_depth < z - radius)
        return guard;
    if (volume->far_depth < z + radius)
        flags = guard;

    const float y = volume->focal_distance * view_center[1];
    const float x = volume->focal_distance * view_center[0];
    const float half_guard = 2046.0f * z;
    const float rr = radius * radius;
    /* Opposite planes share a squared normal. Only the smaller signed
     * distance can change the pair's result. Keep the original division
     * and the distinct tests for inner and outer tangency. */
    const float ax = __builtin_fabsf(x), ay = __builtin_fabsf(y);
    const int gy = sphere_side(half_guard - ay, volume->guard_plane_squared, rr);
    const int gx = sphere_side(half_guard - ax, volume->guard_plane_squared, rr);
    if (gy < 0 || gx < 0)
        return guard;
    if (gy || gx)
        flags |= guard | viewport;

    const float hy = z * volume->height_over_aspect / 2.0f;
    const float hx = z * volume->width_over_aspect / 2.0f;
    const int vy = sphere_side(hy - ay, volume->height_plane_squared, rr);
    const int vx = sphere_side(hx - ax, volume->width_plane_squared, rr);
    if (vy < 0 || vx < 0)
        return flags | viewport;
    if (vy || vx)
        flags |= viewport;
    return flags | DOTR_MODEL_VOLUME_VISIBLE;
}

dotr_model_route_t dotr_model_volume_route(int volume_flags, int has_alpha, int point_in_range)
{
    if (!(volume_flags & DOTR_MODEL_VOLUME_VISIBLE))
        return DOTR_MODEL_CULLED;
    if ((volume_flags & DOTR_MODEL_VOLUME_GUARD) || has_alpha || point_in_range)
        return DOTR_MODEL_NORMAL;
    return DOTR_MODEL_FAST;
}
