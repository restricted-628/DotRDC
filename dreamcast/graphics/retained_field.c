#include "retained_field.h"

#include <errno.h>
#include <string.h>

int dotr_retained_field_bind(dotr_retained_field_mesh_t *out,
                             const pvr_chunk_cache_draw_t *draw, size_t projected_count) {
    if(!out || !draw || !projected_count)
        return -EINVAL;
    const pvr_chunk_model_cache_t *cache = &draw->cache;
    if(cache->version != PVR_CHUNK_CACHE_VERSION || !cache->vertex_count || !cache->source_indices)
        return -EINVAL;
    for(size_t i = 0; i < cache->vertex_count; ++i) {
        if(cache->source_indices[i] >= projected_count)
            return -ERANGE;
    }
    *out = (dotr_retained_field_mesh_t){cache, projected_count};
    return 0;
}

static pvr_vertex_t make_vertex(const pvr_vertex_t *base, const dotr_model_vertex_t *projection,
                                float gs_x, float viewport_offset, unsigned flags) {
    const uint8_t *color = projection->rgba;
    return (pvr_vertex_t){
        .flags = flags, .x = projection->screen[0] - gs_x,
        .y = projection->screen[1] + viewport_offset, .z = projection->q,
        .u = base->u, .v = base->v,
        .argb = (uint32_t)color[3] << 24 | (uint32_t)color[0] << 16 |
                (uint32_t)color[1] << 8 | color[2],
        .oargb = (base->oargb & 0x00ffffffu) | (uint32_t)(255u - projection->fog) << 24,
    };
}

static bool frame_valid(const dotr_retained_field_mesh_t *mesh,
                        const dotr_model_vertex_t *vertices, const bool *visible,
                        const pvr_poly_hdr_t *const *materials, void *output,
                        size_t capacity, const size_t *written) {
    if(!mesh || !mesh->cache || !vertices || !visible || !materials || !output || !written ||
       ((uintptr_t)output & 31u) || (*written & 31u) || *written > capacity)
        return false;
    for(size_t i = 0; i < mesh->cache->strip_count; ++i) {
        if(!materials[i])
            return false;
    }
    return true;
}

typedef struct {
    dotr_field_packet_buffer_t buffer;
    const pvr_poly_hdr_t *active;
} field_writer_t;

static bool buffer_valid(const dotr_field_packet_buffer_t *buffer) {
    return buffer && buffer->packets && buffer->bytes <= buffer->capacity &&
           !(((uintptr_t)buffer->packets | buffer->bytes) & 31u);
}

static int emit_bound(const pvr_chunk_model_cache_t *cache,
                      const dotr_model_vertex_t *vertices, const bool *visible,
                      const pvr_poly_hdr_t *const *materials,
                      float gs_x, float gs_y, float viewport_y,
                      dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout) {
    _Static_assert(sizeof(pvr_poly_hdr_t) == sizeof(pvr_vertex_t), "32-byte TA packet");
    field_writer_t writers[2] = {{.buffer = *opaque}};
    if(cutout)
        writers[1].buffer = *cutout;
    const float viewport_offset = viewport_y - gs_y;

    for(size_t strip = 0; strip < cache->strip_count; ++strip) {
        const pvr_chunk_cached_strip_t *record = &cache->strips[strip];
        const size_t first = record->first_vertex;
        const size_t count = record->vertex_count;
        const uint16_t *indices = cache->source_indices + first;
        const pvr_poly_hdr_t *header = materials[strip];
        field_writer_t *writer = &writers[cutout && header->m0.list_type == PVR_LIST_PT_POLY];
        dotr_field_packet_buffer_t *buffer = &writer->buffer;
        uint8_t *packets = buffer->packets;
        for(size_t begin = 0; begin < count;) {
            if(!visible[indices[begin]]) {
                ++begin;
                continue;
            }
            size_t end = begin + 1;
            while(end < count && visible[indices[end]])
                ++end;
            if(end - begin >= 3) {
                /* Beginning at an odd source corner needs one degenerate
                 * triangle to preserve every surviving triangle's winding. */
                const size_t parity = begin & 1u;
                const size_t packet_count = end - begin + parity + (header != writer->active);
                if(packet_count > (buffer->capacity - buffer->bytes) / sizeof(pvr_vertex_t))
                    return -ENOSPC;
                if(header != writer->active) {
                    memcpy(packets + buffer->bytes, header, sizeof(*header));
                    buffer->bytes += sizeof(*header);
                    writer->active = header;
                }
                for(size_t corner = begin - parity; corner < end; ++corner) {
                    const size_t source = corner < begin ? begin : corner;
                    pvr_vertex_t packet = make_vertex(&cache->vertices[first + source],
                        &vertices[indices[source]], gs_x, viewport_offset,
                        corner + 1 == end ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX);
                    memcpy(packets + buffer->bytes, &packet, sizeof(packet));
                    buffer->bytes += sizeof(packet);
                }
            }
            begin = end + (end < count);
        }
    }
    opaque->bytes = writers[0].buffer.bytes;
    if(cutout)
        cutout->bytes = writers[1].buffer.bytes;
    return 0;
}

int dotr_retained_field_emit(const dotr_retained_field_mesh_t *mesh,
                             const dotr_model_vertex_t *vertices, const bool *visible,
                             const pvr_poly_hdr_t *const *materials,
                             float gs_x, float gs_y, float viewport_y,
                             void *output, size_t capacity, size_t *written) {
    if(!frame_valid(mesh, vertices, visible, materials, output, capacity, written))
        return -EINVAL;
    dotr_field_packet_buffer_t span = {output, capacity, *written};
    const int status = emit_bound(mesh->cache, vertices, visible, materials, gs_x, gs_y, viewport_y,
                                  &span, NULL);
    if(!status)
        *written = span.bytes;
    return status;
}

int dotr_retained_field_emit_prepared(const dotr_retained_field_mesh_t *mesh,
                                     const dotr_model_vertex_t *vertices, const bool *visible,
                                     const pvr_poly_hdr_t *const *materials, float viewport_y,
                                     void *output, size_t capacity, size_t *written) {
    if(!written)
        return -EINVAL;
    dotr_field_packet_buffer_t span = {output, capacity, *written};
    const int status = dotr_retained_field_emit_split(mesh, vertices, visible, materials, viewport_y,
                                                     &span, NULL);
    if(!status)
        *written = span.bytes;
    return status;
}

int dotr_retained_field_emit_split(const dotr_retained_field_mesh_t *mesh,
                                   const dotr_model_vertex_t *vertices, const bool *visible,
                                   const pvr_poly_hdr_t *const *materials, float viewport_y,
                                   dotr_field_packet_buffer_t *opaque,
                                   dotr_field_packet_buffer_t *cutout) {
    if(!buffer_valid(opaque) || (cutout && !buffer_valid(cutout)))
        return -EINVAL;
    return emit_bound(mesh->cache, vertices, visible, materials, 0.0f, 0.0f, viewport_y, opaque, cutout);
}

int dotr_retained_field_capture(const dotr_retained_field_mesh_t *mesh, unsigned slot,
                                const pvr_poly_hdr_t *const *materials,
                                dotr_field_project_t project, void *context,
                                dotr_model_vertex_t *projected, bool *visible,
                                float gs_x, float gs_y, float viewport_y,
                                void *output, size_t capacity, size_t *written) {
    if(!project || !frame_valid(mesh, projected, visible, materials, output, capacity, written))
        return -EINVAL;
    dotr_field_placement_t placements[DOTR_FIELD_CAPACITY];
    const int count = dotr_duel_capture_base_field(placements, DOTR_FIELD_CAPACITY);
    if(count < 0)
        return -ENOTSUP;
    for(int i = 0; i < count; ++i) {
        if(placements[i].model_slot != slot)
            return -ENOTSUP;
    }

    dotr_field_packet_buffer_t span = {output, capacity, *written};
    for(int i = 0; i < count; ++i) {
        int status = project(&placements[i], projected, visible, context);
        if(status < 0)
            return status;
        status = emit_bound(mesh->cache, projected, visible, materials, gs_x, gs_y,
                            viewport_y, &span, NULL);
        if(status < 0)
            return status;
    }
    *written = span.bytes;
    return 0;
}
