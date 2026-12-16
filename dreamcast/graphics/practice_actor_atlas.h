#ifndef DOTR_PRACTICE_ACTOR_ATLAS_H
#define DOTR_PRACTICE_ACTOR_ATLAS_H

#include "practice_actor_assets.h"
#include "retained_field.h"
#include <errno.h>
#include <string.h>

/* Each sheet occupies one contiguous range of strips.
 * Its protected cells are not transposed and preserve the source width. */
static inline int dotr_actor_sheet_view(dotr_field_uv_range_t *out, const dotr_practice_actor_plan_t *plan,
                                       const dotr_actor_texture_plan_t *sheet, unsigned view) {
    const dotr_actor_atlas_t *atlas = sheet->atlas;
    const dotr_actor_surface_extent_t *source = plan->surface + sheet->surface;
    if(!atlas || atlas->span_count != 1 || view >= atlas->view_count ||
       atlas->views[view].transpose || source->width != atlas->side)
        return -EBADMSG;
    float scale = 1.0f / atlas->side;
    out->first = atlas->spans[0].first;
    out->end = atlas->spans[0].end;
    out->du = atlas->views[view].u * scale;
    out->dv = atlas->views[view].v * scale;
    out->scale_v = source->height * scale;
    return 0;
}

static inline int dotr_atlas_range(const dotr_retained_field_mesh_t *mesh, size_t first, size_t end,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout) {
    dotr_retained_field_mesh_t part = *mesh;
    pvr_chunk_model_cache_t cache;
    dotr_actor_geometry_t actor;
    if(mesh->actor) {
        actor = *mesh->actor;
        actor.strips += first;
        actor.strip_count = end - first;
        part.actor = &actor;
    } else {
        cache = *mesh->cache;
        cache.strips += first;
        cache.strip_count = end - first;
        part.cache = &cache;
    }
    return dotr_retained_field_emit_split(&part, vertices, visible, materials + first,
                                          viewport_y, opaque, cutout);
}

/* Only opaque moving strips need a UV adjustment. Emit the original
 * visibility runs (including odd-entry degenerates), then map their fresh
 * packets. Neither the source cache nor previously captured banks change. */
static inline int dotr_actor_atlas_emit(const dotr_actor_atlas_t *atlas, const uint8_t views[2],
    const dotr_actor_surface_extent_t *source, const dotr_retained_field_mesh_t *mesh,
    const dotr_model_vertex_t *vertices, const bool *visible, const pvr_poly_hdr_t *const *materials,
    float viewport_y, dotr_field_packet_buffer_t *opaque) {
    const size_t count = dotr_mesh_strips(mesh);
    dotr_field_packet_buffer_t output = *opaque;
    const float scale = 1.0f / atlas->side;
    const float su = source->width * scale, sv = source->height * scale;
    size_t first = 0;
    for(unsigned i = 0; i <= atlas->span_count; ++i) {
        const dotr_actor_uv_span_t *span = i < atlas->span_count ? atlas->spans+i : NULL;
        const size_t start = span ? span->first : count;
        if(start < first || start > count)
            return -EBADMSG;
        if(first < start) {
            int rc = dotr_atlas_range(mesh, first, start, vertices, visible, materials,
                                                     viewport_y, &output, NULL);
            if(rc < 0)
                return rc;
        }
        if(!span)
            break;
        if(span->end <= start || span->end > count || span->group >= 2 ||
           views[span->group] >= atlas->view_count)
            return -EBADMSG;
        const dotr_actor_uv_view_t *cell = atlas->views + views[span->group];
        const float du = cell->u * scale, dv = cell->v * scale;
        size_t offset = output.bytes;
        int rc = dotr_atlas_range(mesh, start, span->end, vertices, visible, materials,
                                                 viewport_y, &output, NULL);
        if(rc < 0)
            return rc;
        for(; offset < output.bytes; offset += sizeof(pvr_vertex_t)) {
            uint8_t *packet = (uint8_t *)output.packets + offset;
            uint32_t flags;
            memcpy(&flags, packet, sizeof(flags));
            if(flags != PVR_CMD_VERTEX && flags != PVR_CMD_VERTEX_EOL)
                continue;
            pvr_vertex_t v;
            memcpy(&v, packet, sizeof(v));
            const float u0 = v.u * su, v0 = v.v * sv;
            v.u = (cell->transpose ? v0 : u0) + du;
            v.v = (cell->transpose ? u0 : v0) + dv;
            memcpy(packet, &v, sizeof(v));
        }
        first = span->end;
    }
    opaque->bytes = output.bytes;
    return 0;
}

#endif
