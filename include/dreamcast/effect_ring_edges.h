/* The 30-section overlay ring is closed: each right edge is the next
 * section's left edge. This cache lives for one call with one matrix. */
#ifndef DOTR_EFFECT_RING_EDGES_H
#define DOTR_EFFECT_RING_EDGES_H

#include "dreamcast/effect_project_point.h"

typedef struct {
    u64 xyz[2];
    f32 depth[2];
    unsigned visible;
} dotr_ring_edge_t;

typedef struct {
    dotr_ring_edge_t first, right;
} dotr_ring_edges_t;

static inline void dotr_ring_project_pair(dotr_ring_edge_t *e, void *view,
                                          void *inner, void *outer) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
    _Alignas(16) float pair[2][4];
    dotr_mesh_sample(pair[0],inner);
    dotr_mesh_sample(pair[1],outer);
    e->visible=dotr_b_mesh_samples(pair,view,e->xyz,e->depth,2,sizeof(e->xyz[0]));
#else
    e->visible = !!dotr_effect_project_point(inner, view, &e->xyz[0], &e->depth[0]);
    e->visible |= (!!dotr_effect_project_point(outer, view, &e->xyz[1], &e->depth[1])) << 1;
#endif
}

static inline void dotr_ring_store_pair(const dotr_ring_edge_t *e, u8 *p,
                                        unsigned stride, f32 *depth) {
    for (unsigned k = 0; k < 2; ++k) {
        if (e->visible & (1u << k)) {
            /* Ex3d_RotTransPers owns XYZ, not the destination's flag byte.
             * On rejection it writes neither the packet nor the depth. */
            __builtin_memcpy(p + k * stride, &e->xyz[k], 7);
            depth[k] = e->depth[k];
        }
    }
}

static inline unsigned dotr_ring_project_section(dotr_ring_edges_t *cache, int i,
        void *view, void *first_in, void *first_out, void *next_in, void *next_out,
        void *xyz0, unsigned stride, f32 depth[4]) {
    if (i == 0)
        dotr_ring_project_pair(&cache->first, view, first_in, first_out);
    const dotr_ring_edge_t *left = i ? &cache->right : &cache->first;
    unsigned mask = left->visible;
    dotr_ring_store_pair(left, xyz0, stride, depth);
    if (i < 29)
        dotr_ring_project_pair(&cache->right, view, next_in, next_out);
    const dotr_ring_edge_t *right = i < 29 ? &cache->right : &cache->first;
    dotr_ring_store_pair(right, (u8 *)xyz0 + 2 * stride, stride, depth + 2);
    return (mask | (right->visible << 2)) << 20;
}
#endif
