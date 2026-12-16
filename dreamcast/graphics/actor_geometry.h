#ifndef DOTR_ACTOR_GEOMETRY_H
#define DOTR_ACTOR_GEOMETRY_H

#include "retained_field.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* Allocate one game-owned block. The SDK already validated all source
 * indices. No pointers into the temporary SDK cache survive this call. */
static inline int dotr_field_pack_actor(dotr_actor_geometry_t **out, const pvr_chunk_model_cache_t *cache) {
    if(!out || !cache || !cache->strips || !cache->vertices || !cache->source_indices ||
       !cache->strip_count || !cache->vertex_count)
        return -EINVAL;
    const size_t n = cache->vertex_count, s = cache->strip_count;
    if(n > UINT16_MAX || s > UINT16_MAX)
        return -EOVERFLOW;
    bool varying = false;
    for(size_t i = 0; i < s; ++i) {
        const pvr_chunk_cached_strip_t *strip = cache->strips + i;
        size_t first = strip->first_vertex, count = strip->vertex_count;
        if(first >= n || count < 3 || count > n - first)
            return -EBADMSG;
        const pvr_vertex_t *v = cache->vertices + first;
        for(size_t j = 1; !varying && j < count; ++j)
            varying = ((v[j].oargb ^ v[0].oargb) & 0xffffffu) != 0;
    }
    dotr_actor_geometry_t *g = malloc(sizeof(*g) + s * sizeof(dotr_actor_strip_t) +
        n * (sizeof(dotr_actor_uv_t) + sizeof(uint16_t) + (varying ? sizeof(uint32_t) : 0)));
    if(!g) return -ENOMEM;
    dotr_actor_strip_t *runs = (void *)(g + 1);
    dotr_actor_uv_t *uv = (void *)(runs + s);
    uint32_t *rgb = (void *)(uv + n);
    uint16_t *indices = (void *)(rgb + (varying ? n : 0));
    for(size_t i = 0; i < s; ++i) {
        const pvr_chunk_cached_strip_t *strip = cache->strips + i;
        runs[i] = (dotr_actor_strip_t){strip->first_vertex, strip->vertex_count,
            (strip->state.diffuse_argb & 0xff000000u) |
            (cache->vertices[strip->first_vertex].oargb & 0xffffffu)};
    }
    for(size_t i = 0; i < n; ++i) {
        const pvr_vertex_t *v = cache->vertices + i;
        uv[i] = (dotr_actor_uv_t){v->u, v->v};
        if(varying) rgb[i] = v->oargb;
    }
    memcpy(indices, cache->source_indices, n * sizeof(*indices));
    *g = (dotr_actor_geometry_t){runs, uv, varying ? rgb : NULL, indices, s, n};
    *out = g;
    return 0;
}
#endif
