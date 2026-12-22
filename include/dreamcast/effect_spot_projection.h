/* One LkPrim_SortSpot call owns one view and one disc. The first rim
 * sample uses sin/cos(0); the final one uses the authored (radius, 0)
 * directly. Do not weld these two samples, even on a one-sector disc. */
#ifndef DOTR_EFFECT_SPOT_PROJECTION_H
#define DOTR_EFFECT_SPOT_PROJECTION_H

#include "dreamcast/effect_project_point.h"

typedef struct {
    u64 xyz;
    f32 depth;
    unsigned valid;
} dotr_spot_point_t;

typedef struct {
    dotr_spot_point_t center, rim;
} dotr_spot_cache_t;

static inline unsigned dotr_spot_store(const dotr_spot_point_t *p, void *xyz, f32 *depth) {
    if (!p->valid)
        return 0;
    /* The projector writes XY and 24-bit Z, not the packet flag byte. */
    __builtin_memcpy(xyz, &p->xyz, 7);
    *depth = p->depth;
    return 1;
}

static inline unsigned dotr_spot_project(dotr_spot_cache_t *cache, int i, int count,
        f32 step, f32 radius, f32 z, void *view, void *center, void *left,
        void *right, f32 depth[3]) {
    Vec4f v = {0, 0, z, 1};
    if (!i) {
        cache->center.valid = !!dotr_effect_project_point(&v, view, &cache->center.xyz, &cache->center.depth);
        f32 angle = step * i;
        v.x = radius * func_0020B620(angle);
        v.y = radius * func_0020B730(angle);
        cache->rim.valid = !!dotr_effect_project_point(&v, view, &cache->rim.xyz, &cache->rim.depth);
    }
    unsigned visible = dotr_spot_store(&cache->center, center, &depth[0]);
    visible |= dotr_spot_store(&cache->rim, left, &depth[1]) << 1;
    if (i == count - 1) {
        v.x = radius;
        v.y = 0;
    } else {
        f32 angle = step * (i + 1);
        v.x = radius * func_0020B620(angle);
        v.y = radius * func_0020B730(angle);
    }
    cache->rim.valid = !!dotr_effect_project_point(&v, view, &cache->rim.xyz, &cache->rim.depth);
    visible |= dotr_spot_store(&cache->rim, right, &depth[2]) << 2;
    return visible << 20;
}
#endif
