#include "duel_leader_base_draw.h"
#include "practice_projection.h"

#include <dc/pvr_geometry.h>
#include <errno.h>
#include <string.h>

enum { QUAD_VERTICES = 2 * PVR_FRUSTUM_CLIP_MAX_VERTICES,
       OUTLINE_VERTICES = 4 * PVR_GEOMETRY_LINE_VERTICES };

int dotr_duel_leader_bind(dotr_duel_leader_material_t *out, pvr_ptr_t atlas,
                          unsigned bank, pvr_filter_mode_t filter, pvr_uv_clamp_t clamp) {
    if(!out || !atlas || bank >= 4 || (filter != PVR_FILTER_NONE && filter != PVR_FILTER_BILINEAR))
        return -EINVAL;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, PVR_TXRFMT_PAL8BPP | PVR_TXRFMT_8BPP_PAL(bank),
                     256, 128, atlas, filter);
    c.gen.culling = PVR_CULLING_NONE;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp = clamp;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_INVSRCALPHA;
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_ENABLE;
    pvr_poly_compile(&out->fill, &c);

    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.gen.culling = PVR_CULLING_NONE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_ONE;
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_ENABLE;
    pvr_poly_compile(&out->outline, &c);
    return 0;
}

static int append(void *packets, size_t capacity, size_t *used,
                  const pvr_poly_hdr_t *header, const pvr_vertex_t *vertices, size_t count) {
    if(!count)
        return 0;
    const size_t vertex_bytes = count * sizeof(*vertices);
    const size_t bytes = sizeof(*header) + vertex_bytes;
    if(bytes > capacity - *used)
        return -ENOSPC;
    uint8_t *out = (uint8_t *)packets + *used;
    memcpy(out, header, sizeof(*header));
    memcpy(out + sizeof(*header), vertices, vertex_bytes);
    *used += bytes;
    return 0;
}

static int emit_base(const dotr_duel_leader_material_t *material, const dotr_duel_leader_base_t *base,
                     const pvr_frustum_t *frustum, void *packets, size_t capacity, size_t *used) {
    if(base->side > 1 || base->opacity > 128 || base->intensity > 128)
        return -ENOTSUP;
    const uint32_t alpha = ((base->opacity * 255u + 64u) >> 7) << 24;
    const uint32_t rgb = ((base->intensity * 255u + 64u) >> 7) * 0x010101u;

    _Alignas(32) pvr_vertex_t corners[4];
    for(unsigned i = 0; i < 4; ++i) {
        corners[i] = (pvr_vertex_t){
            .flags = PVR_CMD_VERTEX, .x = base->corners[i][0],
            .y = base->corners[i][1], .z = base->corners[i][2],
            .u = base->side * 0.5f + (i >= 2 ? 0.5f : 0.0f),
            .v = i == 0 || i == 3 ? 0.0f : 1.0f, .argb = alpha | rgb,
        };
    }
    _Alignas(32) pvr_vertex_t fill[QUAD_VERTICES];
    size_t fill_count = 0;
    for(unsigned i = 0; i < 2; ++i) {
        _Alignas(32) const pvr_vertex_t triangle[] = {corners[0], corners[i+1], corners[i+2]};
        pvr_frustum_clip_result_t result;
        if(pvr_frustum_clip_triangle(fill + fill_count, QUAD_VERTICES - fill_count,
                                     triangle, frustum, 0, &result) < 0)
            return -errno;
        fill_count += result.output_vertices;
    }
    const int status = append(packets, capacity, used, &material->fill, fill, fill_count);
    if(status < 0 || !base->outline)
        return status;

    const uint32_t outline_argb = alpha | (uint32_t)base->outline_rgb[0] << 16 |
                                  (uint32_t)base->outline_rgb[1] << 8 | base->outline_rgb[2];
    for(unsigned i = 0; i < 4; ++i)
        corners[i].argb = outline_argb;
    _Alignas(32) pvr_vertex_t lines[OUTLINE_VERTICES];
    size_t line_count = 0;
    for(unsigned i = 0; i < 4; ++i) {
        _Alignas(32) const pvr_vertex_t edge[] = {corners[i], corners[(i+1)&3]};
        _Alignas(32) pvr_vertex_t endpoints[2];
        pvr_frustum_segment_result_t clip;
        if(pvr_frustum_clip_segment(endpoints, edge, frustum, 0, &clip) < 0)
            return -errno;
        if(clip.visible) {
            pvr_geometry_result_t result;
            if(pvr_geometry_expand_line(lines + line_count, endpoints, 1.0f, &result) < 0)
                return -errno;
            line_count += result.produced_vertices;
        }
    }
    return append(packets, capacity, used, &material->outline, lines, line_count);
}

int dotr_duel_leader_append(const dotr_duel_leader_material_t *material,
                            const dotr_duel_leader_layer_t *layer,
                            const dotr_model_view_t *view, void *packets,
                            size_t capacity, size_t *written) {
    if(!material || !layer || layer->count > DOTR_DUEL_LEADER_BASES || !view ||
       !packets || !written || *written > capacity || (((uintptr_t)packets | *written) & 31u))
        return -EINVAL;
    if(!layer->count)
        return 0;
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

    size_t used = *written;
    for(unsigned i = 0; i < layer->count; ++i) {
        const int status = emit_base(material, &layer->bases[i], &frustum,
                                     packets, capacity, &used);
        if(status < 0)
            return status;
    }
    *written = used;
    return 0;
}
