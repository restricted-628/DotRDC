#ifndef DOTR_BOARD_LOD_H
#define DOTR_BOARD_LOD_H

#include "retained_field.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* The authenticated polygon member has one optional trailer. Its Chunk
 * prefix always ends ff 00. The prefix can be only halfword aligned. */
static inline size_t dotr_board_polygon_bytes(const void *data, size_t bytes) {
    const uint8_t *p = data;
    if(bytes < 8 || memcmp(p + bytes - 4, "BLOD", 4)) return bytes;
    uint32_t prefix;
    memcpy(&prefix, p + bytes - 8, sizeof(prefix));
    return prefix <= bytes-8 && !(prefix & 1) ? prefix : 0;
}

/* Same strip ordinals, so every animated view, header and UV interval
 * remains valid. Expand once while the soon-to-retire read is still owned. */
static inline int dotr_board_unpack_lod(dotr_actor_geometry_t **out,
        const dotr_actor_geometry_t *full, const uint16_t *words, size_t bytes) {
    const size_t s = full->strip_count;
    if((bytes & 1) || bytes/2 <= s) return -EBADMSG;
    const size_t n = bytes/2 - s;
    if(n > full->vertex_count) return -EBADMSG;
    dotr_actor_geometry_t *g = malloc(sizeof(*g) + s*sizeof(dotr_actor_strip_t) +
        n*(sizeof(dotr_actor_uv_t) + sizeof(uint16_t) + (full->offsets ? sizeof(uint32_t) : 0)));
    if(!g) return -ENOMEM;
    dotr_actor_strip_t *runs = (void *)(g+1);
    dotr_actor_uv_t *uv = (void *)(runs+s);
    uint32_t *rgb = (void *)(uv+n);
    uint16_t *indices = (void *)(rgb + (full->offsets ? n : 0));
    size_t at = 0;
    for(size_t i=0; i<s; ++i) {
        size_t count = words[i];
        if((count && count<3) || count > n-at) goto invalid;
        runs[i] = (dotr_actor_strip_t){at, count, full->strips[i].alpha_rgb};
        at += count;
    }
    if(at != n) goto invalid;
    for(size_t i=0; i<n; ++i) {
        unsigned j = words[s+i];
        if(j >= full->vertex_count) goto invalid;
        indices[i] = full->indices[j];
        uv[i] = full->uv[j];
        if(full->offsets) rgb[i] = full->offsets[j];
    }
    *g = (dotr_actor_geometry_t){runs, uv, full->offsets ? rgb : NULL, indices, s, n};
    *out = g;
    return 0;
invalid:
    free(g);
    return -EBADMSG;
}

/* World units, not packed depth. The centered tutorial camera is 500
 * units away. Keep the close board focus at full resolution. */
static inline bool dotr_board_distant(unsigned slot, bool other_pass, const float camera[16],
                                      const float pos[3], const float offset[3]) {
    if(!offset || other_pass || slot < 20 || slot > 31) return false;
    float z = camera[14];
    for(unsigned i=0; i<3; ++i)
        z += camera[4*i+2] * (pos[i] + offset[i]);
    return z >= 240.0f;
}

#endif
