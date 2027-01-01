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

/* The board cooker emits one XYZ table, diffuse materials and optional
 * textures, with positive index or float UV strips. The skin supplies
 * positions. Retain only the references and UVs used at draw time, and
 * resolve a material once per strip record for each texture table. */
typedef struct {
    pvr_chunk_render_state_t state;
    size_t end;
    uint8_t type;
} dotr_actor_group_t;

typedef struct dotr_board_source {
    dotr_actor_geometry_t *geometry;
    dotr_actor_group_t *groups;
    size_t samples;
} dotr_board_source_t;

static inline int dotr_board_geometry(dotr_board_source_t *out, const pvr_chunk_model_t *raw) {
    const uint32_t *xyz = raw->vertex_words;
    if(raw->vertex_word_count < 3 || (xyz[0] & 0xffffu) != PVR_CHUNK_VERTEX_XYZ ||
       (xyz[1] & 0xffffu) || raw->vertex_word_count != 3u + 3u * (xyz[1] >> 16))
        return -ENOTSUP;
    pvr_chunk_model_view_t view;
    if(pvr_chunk_model_open(raw, &view) < 0) return -errno;
    const size_t n = view.info.index_references, s = view.info.strips;
    if(!n || n > UINT16_MAX || !s || s > UINT16_MAX ||
       !view.info.strip_records || view.info.strip_records > s || view.info.requirements)
        return -ENOTSUP;

    dotr_actor_geometry_t *g = malloc(sizeof(*g) + s * sizeof(dotr_actor_strip_t) +
                                      n * (sizeof(dotr_actor_uv_t) + sizeof(uint16_t)));
    if(!g) return -ENOMEM;
    dotr_actor_group_t *groups = malloc(view.info.strip_records * sizeof(*groups));
    if(!groups) {
        free(g);
        return -ENOMEM;
    }
    dotr_actor_strip_t *runs = (void *)(g + 1);
    dotr_actor_uv_t *uv = (void *)(runs + s);
    uint16_t *indices = (void *)(uv + n);
    size_t at = 0, run = 0, group = 0, samples = 0;
    pvr_chunk_render_state_t state = {0};
    pvr_chunk_iterator_t it;
    pvr_chunk_record_t record;
    int rc = -EBADMSG;
    if(pvr_chunk_polygon_iterator_init(&it, raw->polygon_words, raw->polygon_word_count) < 0)
        goto fail;
    int next;
    while((next = pvr_chunk_iterator_next(&it, &record)) > 0) {
        if(record.record_class == PVR_CHUNK_RECORD_END) break;
        const uint16_t *payload = record.payload;
        if(record.type == PVR_CHUNK_MATERIAL_DIFFUSE) {
            state.blend_source = (pvr_blend_mode_t)((record.flags >> 3) & 7);
            state.blend_destination = (pvr_blend_mode_t)(record.flags & 7);
            state.diffuse_argb = payload[0] | ((uint32_t)payload[1] << 16);
            state.present |= PVR_CHUNK_RENDER_BLEND | PVR_CHUNK_RENDER_DIFFUSE;
            continue;
        }
        if(record.type == PVR_CHUNK_TEXTURE) {
            state.texture = (pvr_chunk_texture_state_t){
                .identifier = payload[0] & 0x1fff, .filter = payload[0] >> 14,
                .supersample = (payload[0] >> 13) & 1, .uv_flip = record.flags >> 6,
                .uv_clamp = (record.flags >> 4) & 3, .mipmap_adjust = record.flags & 15,
            };
            state.present |= PVR_CHUNK_RENDER_TEXTURE;
            continue;
        }
        const bool textured = record.type == PVR_CHUNK_STRIP_UV_FLOAT;
        if((!textured && record.type != PVR_CHUNK_STRIP_INDEX) ||
           !(state.present & PVR_CHUNK_RENDER_DIFFUSE)) {
            rc = -ENOTSUP;
            goto fail;
        }
        pvr_chunk_strip_iterator_t strips;
        pvr_chunk_strip_view_t strip;
        if(pvr_chunk_strip_iterator_init(&strips, &record) < 0) goto fail;
        if(!strips.remaining_strips) {
            rc = -ENOTSUP;
            goto fail;
        }
        int more;
        while((more = pvr_chunk_strip_iterator_next(&strips, &strip)) > 0) {
            if(strip.reversed || strip.user_word_count) {
                rc = -ENOTSUP;
                goto fail;
            }
            if(run >= s || strip.vertex_count > n - at) goto fail;
            runs[run++] = (dotr_actor_strip_t){at, strip.vertex_count, state.diffuse_argb & 0xff000000u};
            const uint16_t *word = strip.words;
            for(size_t j = 0; j < strip.vertex_count; ++j, ++at) {
                const unsigned index = *word++;
                if(index >= view.info.vertex_entries) goto fail;
                if(index >= samples) samples = index + 1u;
                indices[at] = index;
                if(textured) {
                    /* UVs can start on an odd halfword. Read four aligned
                     * 16-bit halves without a memcpy call per corner. */
                    typedef uint32_t __attribute__((may_alias)) uv_word_t;
                    uv_word_t *bits = (void *)&uv[at];
                    bits[0] = word[0] | ((uint32_t)word[1] << 16);
                    bits[1] = word[2] | ((uint32_t)word[3] << 16);
                    word += 4;
                } else {
                    uv[at] = (dotr_actor_uv_t){0};
                }
            }
        }
        if(more < 0 || group >= view.info.strip_records) goto fail;
        state.strip_flags = record.flags;
        groups[group++] = (dotr_actor_group_t){state, run, record.type};
    }
    if(next < 0 || at != n || run != s || group != view.info.strip_records) goto fail;
    *g = (dotr_actor_geometry_t){runs, uv, NULL, indices, s, n};
    *out = (dotr_board_source_t){g, groups, samples};
    return 0;
fail:
    free(groups);
    free(g);
    return rc;
}
#endif
