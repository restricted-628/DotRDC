#ifndef DOTR_BOARD_QUAD_H
#define DOTR_BOARD_QUAD_H

#include <dc/pvr_frustum.h>
#include <dc/pvr_geometry.h>
#include <errno.h>

/* The caller reserves the list header and publishes only on success.
 * Inputs and destinations are aligned TA records. */
static inline pvr_vertex_t *dotr_board_reserve(uint8_t *dst, size_t bytes, size_t prefix, size_t *room) {
    *room = bytes > prefix ? (bytes - prefix) / sizeof(pvr_vertex_t) : 0;
    return (void *)(dst + (*room ? prefix : 0));
}

static inline int dotr_board_fill(pvr_vertex_t *out, size_t room, const pvr_vertex_t corners[4],
                                  const pvr_frustum_t *frustum, uint32_t attributes) {
    pvr_frustum_clip_result_t clip;
    if(pvr_frustum_clip_triangle(out, room, corners, frustum, attributes, &clip) < 0)
        return -errno;
    const size_t n = clip.output_vertices;
    _Alignas(32) const pvr_vertex_t second[] = {corners[0], corners[2], corners[3]};
    if(pvr_frustum_clip_triangle(out + n, room - n, second, frustum, attributes, &clip) < 0)
        return -errno;
    return (int)(n + clip.output_vertices);
}

static inline int dotr_board_outline(pvr_vertex_t *out, size_t room, const pvr_vertex_t corners[4],
                                     const pvr_frustum_t *frustum) {
    size_t n = 0;
    _Alignas(32) const pvr_vertex_t closing[] = {corners[3], corners[0]};
    for(unsigned i = 0; i < 4; ++i) {
        _Alignas(32) pvr_vertex_t endpoints[2];
        pvr_frustum_segment_result_t clip;
        if(pvr_frustum_clip_segment(endpoints, i == 3 ? closing : corners + i, frustum, 0, &clip) < 0)
            return -errno;
        if(!clip.visible)
            continue;
        /* A clipped edge can collapse to a point. Even a full bank can
         * accept that case; never let the fixed-size expander overrun it. */
        _Alignas(32) pvr_vertex_t scratch[PVR_GEOMETRY_LINE_VERTICES];
        pvr_vertex_t *dst = room - n >= PVR_GEOMETRY_LINE_VERTICES ? out + n : scratch;
        pvr_geometry_result_t line;
        if(pvr_geometry_expand_line(dst, endpoints, 1.0f, &line) < 0)
            return -errno;
        if(line.produced_vertices > room - n)
            return -ENOSPC;
        n += line.produced_vertices;
    }
    return (int)n;
}

#endif
