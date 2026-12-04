#ifdef DOTR_DREAMCAST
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
    const float guard_distances[] = {half_guard - y, half_guard + y, half_guard - x, half_guard + x};
    for (int i = 0; i < 4; ++i) {
        const int relation = sphere_side(guard_distances[i], volume->guard_plane_squared, rr);
        if (relation < 0)
            return guard;
        if (relation > 0)
            flags |= guard | viewport;
    }

    const float hy = z * volume->height_over_aspect / 2.0f;
    const float hx = z * volume->width_over_aspect / 2.0f;
    const float view_distances[] = {hy - y, hy + y, hx - x, hx + x};
    for (int i = 0; i < 4; ++i) {
        const float norm = i < 2 ? volume->height_plane_squared : volume->width_plane_squared;
        const int relation = sphere_side(view_distances[i], norm, rr);
        if (relation < 0)
            return flags | viewport;
        if (relation > 0)
            flags |= viewport;
    }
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
#endif
