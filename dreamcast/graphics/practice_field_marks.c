#include "practice_field_marks.h"
#include "field_marks.h"
#include "practice_projection.h"

#include <dc/pvr_geometry.h>
#include <errno.h>
#include <string.h>

enum {
    MARK_CLIPPED_FAN = 2 * PVR_FRUSTUM_CLIP_MAX_VERTICES,
    MARK_EXPANDED_BORDER = 3 * 4 * PVR_GEOMETRY_LINE_VERTICES,
};
_Static_assert(MARK_EXPANDED_BORDER >= MARK_CLIPPED_FAN, "mark geometry workspace");

void dotr_practice_mark_materials(dotr_practice_mark_materials_t *out) {
    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    context.gen.culling = PVR_CULLING_NONE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(&out->mix, &context);

    context.blend.src = PVR_BLEND_ONE;
    context.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&out->add, &context);

    context.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile(&out->replace, &context);

    context.blend.src = PVR_BLEND_INVDESTCOLOR;
    pvr_poly_compile(&out->invert, &context);
}

static void square(pvr_vertex_t corners[4], const float position[3], float size) {
    const float x = position[0], y = position[1], z = position[2];
    corners[0] = (pvr_vertex_t){.flags = PVR_CMD_VERTEX, .x = x - size, .y = y, .z = z - size};
    corners[1] = (pvr_vertex_t){.flags = PVR_CMD_VERTEX, .x = x + size, .y = y, .z = z - size};
    corners[2] = (pvr_vertex_t){.flags = PVR_CMD_VERTEX, .x = x + size, .y = y, .z = z + size};
    corners[3] = (pvr_vertex_t){.flags = PVR_CMD_VERTEX, .x = x - size, .y = y, .z = z + size};
}

static int project_mark(pvr_vertex_t *out, const dotr_duel_mark_t *mark,
                        const pvr_frustum_t *frustum) {
    _Alignas(32) pvr_vertex_t corners[4];
    size_t count = 0;
    if(mark->kind == DOTR_DUEL_MARK_HIGHLIGHT) {
        square(corners, mark->position, 24.0f);
        for(unsigned tri = 0; tri < 2; ++tri) {
            _Alignas(32) const pvr_vertex_t input[3] = {corners[0], corners[tri + 1], corners[tri + 2]};
            pvr_frustum_clip_result_t result;
            if(pvr_frustum_clip_triangle(out + count, MARK_CLIPPED_FAN - count, input,
                                         frustum, 0, &result) < 0)
                return -errno;
            count += result.output_vertices;
        }
        return (int)count;
    }
    if(mark->kind != DOTR_DUEL_MARK_BORDER)
        return -EINVAL;
    float size = 24.0f;
    for(unsigned inset = 0; inset < 3; ++inset, size -= 0.2f) {
        square(corners, mark->position, size);
        for(unsigned edge = 0; edge < 4; ++edge) {
            _Alignas(32) const pvr_vertex_t input[2] = {corners[edge], corners[(edge + 1) & 3u]};
            _Alignas(32) pvr_vertex_t endpoints[2];
            pvr_frustum_segment_result_t clip;
            if(pvr_frustum_clip_segment(endpoints, input, frustum, 0, &clip) < 0)
                return -errno;
            if(!clip.visible)
                continue;
            pvr_geometry_result_t result;
            if(pvr_geometry_expand_line(out + count, endpoints, 1.0f, &result) < 0)
                return -errno;
            count += result.produced_vertices;
        }
    }
    return (int)count;
}

static uint32_t rgb(const uint8_t rgba[4], unsigned gain) {
    uint32_t result = 0;
    for(unsigned channel = 0; channel < 3; ++channel) {
        const unsigned value = ((unsigned)rgba[channel] * gain) >> 7;
        result = (result << 8) | (value > 255u ? 255u : value);
    }
    return result;
}

int dotr_practice_append_field_marks(const dotr_practice_mark_materials_t *materials,
                                     const dotr_model_view_t *view, void *packets,
                                     size_t capacity, size_t *written) {
    if(!materials || !view || !packets || !written || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u))
        return -EINVAL;

    dotr_duel_mark_t marks[DOTR_DUEL_MARK_CAPACITY];
    const int found = dotr_duel_capture_field_marks(marks, DOTR_DUEL_MARK_CAPACITY);
    if(found <= 0)
        return found < 0 ? -ENODATA : 0;

    matrix_t world_to_view;
    memcpy(world_to_view, view->world_to_view, sizeof(world_to_view));
    pvr_frustum_t frustum;
    if(dotr_practice_projection(&frustum, &world_to_view,
                                 view->view_to_gs[0][0], view->view_to_gs[1][1],
                                 view->view_to_gs[2][0] - view->gs_origin_x,
                                 view->view_to_gs[2][1] - view->gs_origin_y + 16.0f,
                                 0.0f, 16.0f, view->width, view->height + 16.0f,
                                 view->near_depth, view->far_depth) < 0)
        return -errno;

    uint8_t *dst = (uint8_t *)packets + *written;
    size_t free_bytes = capacity - *written;
    const pvr_poly_hdr_t *last_header = NULL;
    _Alignas(32) pvr_vertex_t vertices[MARK_EXPANDED_BORDER];
    for(int i = 0; i < found; ++i) {
        const dotr_duel_mark_t *mark = &marks[i];
        const unsigned alpha = mark->rgba[3];
        const unsigned mode = mark->alpha_mode;
        const bool opaque = alpha == 255u;
        if(!opaque && (mode > 3u || (mode == 0 && alpha > 128u)))
            return -ENOTSUP;

        const int count = project_mark(vertices, mark, &frustum);
        if(count <= 0) {
            if(count < 0)
                return count;
            continue;
        }

        const pvr_poly_hdr_t *headers[3];
        uint32_t colors[3];
        unsigned layers = 1;
        if(opaque) {
            headers[0] = &materials->replace;
            colors[0] = 0xff000000u | rgb(mark->rgba, 128u);
        } else if(mode == 0) {
            const uint32_t native_alpha = (alpha * 255u + 64u) >> 7;
            headers[0] = &materials->mix;
            colors[0] = native_alpha << 24 | rgb(mark->rgba, 128u);
        } else {
            headers[0] = mode == 3 ? &materials->replace : &materials->add;
            colors[0] = 0xff000000u | rgb(mark->rgba, alpha);
            /* GS alpha slot 2 is max(0, dest - source * alpha). The
             * ordered list evaluates it as invert, saturated add, invert.
             * Reuse the same already projected geometry for all three. */
            if(mode == 2) {
                headers[1] = headers[0];
                colors[1] = colors[0];
                headers[0] = headers[2] = &materials->invert;
                colors[0] = colors[2] = 0xffffffffu;
                layers = 3;
            }
        }

        const size_t vertex_bytes = count * sizeof(*vertices);
        for(unsigned layer = 0; layer < layers; ++layer) {
            const pvr_poly_hdr_t *header = headers[layer];
            const size_t header_bytes = header == last_header ? 0 : sizeof(*header);
            if(vertex_bytes + header_bytes > free_bytes)
                return -ENOSPC;
            if(header_bytes) {
                memcpy(dst, header, header_bytes);
                dst += header_bytes;
                last_header = header;
            }
            for(int vertex = 0; vertex < count; ++vertex)
                vertices[vertex].argb = colors[layer];
            memcpy(dst, vertices, vertex_bytes);
            dst += vertex_bytes;
            free_bytes -= header_bytes + vertex_bytes;
        }
    }
    *written = capacity - free_bytes;
    return 0;
}
