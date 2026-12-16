/* Type 1/5 radial fans share four even outline points and a center.
 * Odd points occur once. Keep packet flags/depth untouched on clipping. */
#ifndef DOTR_EFFECT_RADIAL_PROJECTION_H
#define DOTR_EFFECT_RADIAL_PROJECTION_H

#include "dreamcast/effect_project_point.h"

typedef struct {
    u64 xyz;
    f32 depth;
    unsigned valid;
} dotr_radial_projected_t;

static inline unsigned dotr_radial_project_sector(dotr_radial_projected_t shared[5],
        unsigned sector, Vec4f *center, const Vec4f outline[8], void *view,
        void *packet_xyz, unsigned stride, f32 depth[4]) {
    if (!sector) {
        for (unsigned k = 0; k < 4; ++k) {
            const Vec4f *v = &outline[2*k];
            Vec4f p = {center->x + v->x, center->y + v->y, center->z + v->z, 1};
            shared[k].valid = !!dotr_effect_project_point(&p, view, &shared[k].xyz, &shared[k].depth);
        }
        shared[4].valid = !!dotr_effect_project_point(center, view, &shared[4].xyz, &shared[4].depth);
    }
    const Vec4f *v = &outline[2*sector+1];
    Vec4f p = {center->x + v->x, center->y + v->y, center->z + v->z, 1};
    unsigned mask = !!dotr_effect_project_point(&p, view, packet_xyz, depth);
    const unsigned indices[] = {sector < 2 ? 1u : 3u,
                                sector == 1 || sector == 2 ? 2u : 0u, 4};
    for (unsigned k = 0; k < 3; ++k) {
        const dotr_radial_projected_t *corner = &shared[indices[k]];
        if (corner->valid) {
            __builtin_memcpy((u8 *)packet_xyz + (k+1)*stride, &corner->xyz, 7);
            depth[k+1] = corner->depth;
            mask |= 2u << k;
        }
    }
    return mask << 20;
}
#endif
