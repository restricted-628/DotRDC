#include "practice_opaque_stage.h"
#include "field_stage_models.h"
#include "practice_projection.h"

#include <errno.h>
#include <string.h>

typedef struct {
    const dotr_practice_draw_view_t *view;
    dotr_practice_model_work_t *work;
    dotr_field_packet_buffer_t opaque, cutout;
    uint8_t fog_rgba[4];
    bool fog_set;
    bool raised_frustum_ready;
    pvr_frustum_t raised_frustum;
} opaque_frame_t;

static unsigned model_slot(unsigned binding) {
    if(binding < DOTR_PRACTICE_OPAQUE_STAGE_MODELS)
        return binding;
    if(binding < DOTR_PRACTICE_OPAQUE_BINDINGS)
        return 74u + binding - DOTR_PRACTICE_OPAQUE_STAGE_MODELS;
    return 5u + binding - DOTR_PRACTICE_OPAQUE_BINDINGS;
}

static unsigned binding_count(const dotr_practice_assets_t *assets, uint32_t lease) {
    return dotr_practice_assets_model(assets, lease, 5) ?
           DOTR_PRACTICE_MAX_OPAQUE_BINDINGS : DOTR_PRACTICE_OPAQUE_BINDINGS;
}

int dotr_practice_opaque_strip_count(const dotr_practice_assets_t *assets, uint32_t lease,
                                    size_t *strip_count) {
    if(!strip_count)
        return -EINVAL;
    size_t total = 0;
    const unsigned count = binding_count(assets, lease);
    for(unsigned i = 0; i < count; ++i) {
        const dotr_practice_model_asset_t *asset = dotr_practice_assets_model(assets, lease, model_slot(i));
        if(!asset)
            return -ENODATA;
        if(asset->geometry->cache.strip_count > SIZE_MAX - total)
            return -EOVERFLOW;
        total += asset->geometry->cache.strip_count;
    }
    *strip_count = total;
    return 0;
}

int dotr_practice_opaque_stage_bind(dotr_practice_opaque_stage_t *out,
                                    const dotr_practice_assets_t *assets, uint32_t lease,
                                    const pvr_poly_cxt_t *base, dotr_practice_opaque_storage_t *storage) {
    if(!out || !base || !storage || !storage->headers || !storage->material_slots)
        return -EINVAL;
    size_t strips;
    int status = dotr_practice_opaque_strip_count(assets, lease, &strips);
    if(status < 0)
        return status;
    if(strips > storage->strip_capacity)
        return -ENOSPC;

    dotr_practice_opaque_stage_t stage = {0};
    pvr_poly_cxt_t sides;
    pvr_poly_cxt_col(&sides, PVR_LIST_OP_POLY);
    sides.depth = base->depth;
    sides.gen.culling = PVR_CULLING_NONE;
    sides.gen.fog_type = PVR_FOG_DISABLE;
    pvr_poly_compile(&stage.raised_sides, &sides);
    size_t offset = 0;
    const unsigned bindings = binding_count(assets, lease);
    for(unsigned i = 0; i < bindings; ++i) {
        const unsigned slot = model_slot(i);
        const dotr_practice_model_asset_t *asset = dotr_practice_assets_model(assets, lease, slot);
        const size_t count = asset->geometry->cache.strip_count;
        status = dotr_practice_opaque_bind(&storage->models[i], asset, base,
                                          storage->headers + offset, storage->material_slots + offset, count);
        if(status < 0)
            return status;
        if(slot < DOTR_PRACTICE_OPAQUE_STAGE_MODELS)
            stage.stage[slot] = &storage->models[i];
        else if(slot == 5 || slot == 6)
            stage.leaders[slot - 5] = &storage->models[i];
        else
            stage.terrain[slot - 74] = &storage->models[i];
        offset += count;
    }
    *out = stage;
    return 0;
}

static const dotr_practice_model_draw_t *stage_binding(const dotr_practice_opaque_stage_t *stage,
                                                        unsigned slot) {
    if(slot < DOTR_PRACTICE_OPAQUE_STAGE_MODELS)
        return stage->stage[slot];
    if(slot == 5 || slot == 6)
        return stage->leaders[slot - 5];
    return NULL;
}

static bool slot_matches(const dotr_practice_model_draw_t *model, unsigned slot) {
    return model && model->asset->slot == slot;
}

static int append_raised_sides(opaque_frame_t *frame, const pvr_poly_hdr_t *header,
                               const float position[3]) {
    if(!frame->raised_frustum_ready) {
        const dotr_model_view_t *view = &frame->view->view;
        matrix_t world_to_view;
        memcpy(world_to_view, view->world_to_view, sizeof(world_to_view));
        if(dotr_practice_projection(&frame->raised_frustum, &world_to_view,
                                     view->view_to_gs[0][0], view->view_to_gs[1][1],
                                     view->view_to_gs[2][0] - view->gs_origin_x,
                                     view->view_to_gs[2][1] - view->gs_origin_y + 16.0f,
                                     0.0f, 16.0f, view->width, view->height + 16.0f,
                                     view->near_depth, view->far_depth) < 0)
            return -errno;
        frame->raised_frustum_ready = true;
    }

    /* SzDuel_DrawBoxCursor_Pipe emits four black, untextured side fans
     * in this order for a raised tile: near, far, left, right. */
    const float x0 = position[0] - 24.0f, x1 = position[0] + 24.0f;
    const float z0 = position[2] - 24.0f, z1 = position[2] + 24.0f;
    const float top = position[1] - 35.0f, bottom = -35.0f;
    static const uint8_t edges[4][2] = {{0, 1}, {3, 2}, {0, 3}, {2, 1}};
    const float x[4] = {x0, x1, x1, x0}, z[4] = {z0, z0, z1, z1};
    static const uint8_t fan[2][3] = {{0, 1, 2}, {0, 2, 3}};
    const size_t start = frame->opaque.bytes;
    size_t cursor = start;
    for(unsigned edge = 0; edge < 4; ++edge) {
        const unsigned a = edges[edge][0], b = edges[edge][1];
        const pvr_vertex_t face[4] = {
            {.flags = PVR_CMD_VERTEX, .x = x[a], .y = top,    .z = z[a], .argb = 0xff000000},
            {.flags = PVR_CMD_VERTEX, .x = x[a], .y = bottom, .z = z[a], .argb = 0xff000000},
            {.flags = PVR_CMD_VERTEX, .x = x[b], .y = bottom, .z = z[b], .argb = 0xff000000},
            {.flags = PVR_CMD_VERTEX, .x = x[b], .y = top,    .z = z[b], .argb = 0xff000000},
        };
        for(unsigned triangle = 0; triangle < 2; ++triangle) {
            const uint8_t *corner = fan[triangle];
            const _Alignas(32) pvr_vertex_t input[3] = {face[corner[0]], face[corner[1]], face[corner[2]]};
            _Alignas(32) pvr_vertex_t projected[PVR_FRUSTUM_CLIP_MAX_VERTICES];
            pvr_frustum_clip_result_t result;
            if(pvr_frustum_clip_triangle(projected, PVR_FRUSTUM_CLIP_MAX_VERTICES, input,
                                         &frame->raised_frustum, 0, &result) < 0)
                return -errno;
            if(!result.output_vertices)
                continue;
            const size_t bytes = result.output_vertices * sizeof(*projected);
            const size_t prefix = cursor == start ? sizeof(*header) : 0;
            if(prefix + bytes > frame->opaque.capacity - cursor)
                return -ENOSPC;
            cursor += prefix;
            memcpy((uint8_t *)frame->opaque.packets + cursor, projected, bytes);
            cursor += bytes;
        }
    }
    if(cursor != start) {
        memcpy((uint8_t *)frame->opaque.packets + start, header, sizeof(*header));
        frame->opaque.bytes = cursor;
    }
    return 0;
}

static int append_model(opaque_frame_t *frame, const dotr_practice_model_state_t *state,
                        const float position[3], const int rotation[3]) {
    const size_t op_before = frame->opaque.bytes, pt_before = frame->cutout.bytes;
    int status = dotr_practice_opaque_append_split(state, frame->view, position, rotation,
                                                    frame->work, 16.0f, &frame->opaque,
                                                    frame->cutout.packets ? &frame->cutout : NULL);
    if(status < 0 || (frame->opaque.bytes == op_before && frame->cutout.bytes == pt_before))
        return status;

    const uint8_t *fog = state->lighting.light.fog_rgba;
    if(frame->fog_set && memcmp(frame->fog_rgba, fog, sizeof(frame->fog_rgba)))
        return -ENOTSUP;
    memcpy(frame->fog_rgba, fog, sizeof(frame->fog_rgba));
    frame->fog_set = true;
    return 0;
}

static const dotr_practice_model_draw_t *terrain_binding(const dotr_practice_opaque_stage_t *stage,
                                                         unsigned slot) {
    if(slot < 74 || slot >= 74 + DOTR_PRACTICE_TERRAIN_TYPES)
        return NULL;
    const dotr_practice_model_draw_t *model = stage->terrain[slot - 74];
    return slot_matches(model, slot) ? model : NULL;
}

static int append_tile(opaque_frame_t *frame, const pvr_poly_hdr_t *side_header,
                        const dotr_practice_model_state_t *state,
                        const dotr_field_placement_t *cell) {
    if(cell->height > 0) {
        int status = append_raised_sides(frame, side_header, cell->position);
        if(status < 0)
            return status;
    }
    return append_model(frame, state, cell->position, NULL);
}

static int capture_stage(const dotr_practice_opaque_stage_t *stage,
                          const dotr_practice_draw_view_t *view,
                          dotr_practice_model_work_t *work,
                          void *packets, size_t capacity, size_t *written,
                          uint8_t fog_rgba[4], dotr_field_selection_t *selection,
                          dotr_field_packet_buffer_t *cutout, dotr_practice_selected_tile_t *tile) {
    if(!stage || !view || !work || !packets || !written || !fog_rgba || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u))
        return -EINVAL;

    dotr_field_placement_t cells[DOTR_FIELD_CAPACITY];
    dotr_field_selection_t chosen = {0};
    const int cells_count = selection || tile ?
        dotr_duel_capture_practice_stage(cells, DOTR_FIELD_CAPACITY, &chosen) :
        dotr_duel_capture_base_field(cells, DOTR_FIELD_CAPACITY);
    if(cells_count < 0)
        return -ENOTSUP;
    for(int i = 0; i < cells_count; ++i) {
        if(!terrain_binding(stage, cells[i].model_slot))
            return -ENODATA;
    }
    const dotr_practice_model_draw_t *selected_model = NULL;
    if(chosen.active) {
        selected_model = terrain_binding(stage, chosen.placement.model_slot);
        if(!selected_model)
            return -ENODATA;
    }

    dotr_stage_model_placement_t models[DOTR_STAGE_MODEL_CAPACITY];
    const int model_count = dotr_duel_capture_stage_models(models, DOTR_STAGE_MODEL_CAPACITY);
    if(model_count < 0)
        return -ENOTSUP;
    for(int i = 0; i < model_count; ++i) {
        const unsigned slot = models[i].slot;
        if(!slot_matches(stage_binding(stage, slot), slot))
            return -ENODATA;
    }

    if(!selection && !tile) {
        const int stage_visible = dotr_duel_prepare_retained_stage();
        if(stage_visible <= 0)
            return stage_visible < 0 ? -ENOTSUP : 0;
    }

    opaque_frame_t frame = {
        .view = view, .work = work, .opaque = {packets, capacity, *written},
    };
    if(cutout)
        frame.cutout = *cutout;
    int status;

    dotr_practice_selected_tile_t selected = {.source = chosen};
    if(selected_model) {
        dotr_practice_model_state_t state;
        status = dotr_practice_model_capture(&state, selected_model, view, work);
        if(status < 0)
            return status;
        if(chosen.placement.height > 0) {
            status = append_raised_sides(&frame, &stage->raised_sides, chosen.placement.position);
            if(status < 0)
                return status;
        }
        const size_t op = frame.opaque.bytes, pt = frame.cutout.bytes;
        status = append_model(&frame, &state, chosen.placement.position, NULL);
        if(status < 0)
            return status;
        if(tile) {
            selected.model_packets = (const uint8_t *)packets + op;
            selected.model_bytes = frame.opaque.bytes - op;
            selected.cutout_bytes = frame.cutout.bytes - pt;
        }
    }
    for(int i = 0; i < cells_count;) {
        const unsigned slot = cells[i].model_slot;
        dotr_practice_model_state_t state;
        status = dotr_practice_model_capture(&state, stage->terrain[slot - 74], view, work);
        if(status < 0)
            return status;
        do {
            status = append_tile(&frame, &stage->raised_sides, &state, &cells[i]);
            if(status < 0)
                return status;
            ++i;
        } while(i < cells_count && cells[i].model_slot == slot);
    }
    for(int i = 0; i < model_count;) {
        const unsigned slot = models[i].slot;
        dotr_practice_model_state_t state;
        status = dotr_practice_model_capture(&state, stage_binding(stage, slot), view, work);
        if(status < 0)
            return status;
        do {
            const dotr_stage_model_placement_t *draw = &models[i++];
            status = append_model(&frame, &state,
                                  draw->use_position ? draw->position : NULL,
                                  draw->use_rotation ? draw->rotation : NULL);
            if(status < 0)
                return status;
        } while(i < model_count && models[i].slot == slot);
    }
    *written = frame.opaque.bytes;
    if(cutout)
        cutout->bytes = frame.cutout.bytes;
    if(frame.fog_set)
        memcpy(fog_rgba, frame.fog_rgba, sizeof(frame.fog_rgba));
    if(selection)
        *selection = chosen;
    if(tile)
        *tile = selected;
    return 0;
}

int dotr_practice_capture_opaque_stage(const dotr_practice_opaque_stage_t *stage,
                                       const dotr_practice_draw_view_t *view,
                                       dotr_practice_model_work_t *work,
                                       void *packets, size_t capacity, size_t *written,
                                       uint8_t fog_rgba[4]) {
    return capture_stage(stage, view, work, packets, capacity, written, fog_rgba, NULL, NULL, NULL);
}

int dotr_practice_capture_selected_stage(const dotr_practice_opaque_stage_t *stage,
                                         const dotr_practice_draw_view_t *view,
                                         dotr_practice_model_work_t *work,
                                         void *packets, size_t capacity, size_t *written,
                                         uint8_t fog_rgba[4], dotr_field_selection_t *selection) {
    if(!selection)
        return -EINVAL;
    return capture_stage(stage, view, work, packets, capacity, written, fog_rgba, selection, NULL, NULL);
}


static int capture_split_stage(const dotr_practice_opaque_stage_t *stage,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      dotr_field_packet_buffer_t *opaque,
                                      dotr_field_packet_buffer_t *cutout,
                                      uint8_t fog_rgba[4], dotr_field_selection_t *selection,
                               dotr_practice_selected_tile_t *tile) {
    if(!opaque || !cutout || (!selection && !tile) || !opaque->packets || !cutout->packets ||
       cutout->bytes > cutout->capacity || (((uintptr_t)cutout->packets | cutout->bytes) & 31u))
        return -EINVAL;
    const uintptr_t a = (uintptr_t)opaque->packets, b = (uintptr_t)cutout->packets;
    if(a <= b ? b - a < opaque->capacity : a - b < cutout->capacity)
        return -EINVAL;
    return capture_stage(stage, view, work, opaque->packets, opaque->capacity,
                         &opaque->bytes, fog_rgba, selection, cutout, tile);
}

int dotr_practice_capture_split_stage(const dotr_practice_opaque_stage_t *stage,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      dotr_field_packet_buffer_t *opaque,
                                      dotr_field_packet_buffer_t *cutout,
                                      uint8_t fog_rgba[4], dotr_field_selection_t *selection) {
    if(!selection)
        return -EINVAL;
    return capture_split_stage(stage, view, work, opaque, cutout, fog_rgba, selection, NULL);
}

int dotr_practice_capture_tint_stage(const dotr_practice_opaque_stage_t *stage,
                                     const dotr_practice_draw_view_t *view,
                                     dotr_practice_model_work_t *work,
                                     dotr_field_packet_buffer_t *opaque,
                                     dotr_field_packet_buffer_t *cutout,
                                     uint8_t fog_rgba[4], dotr_practice_selected_tile_t *tile) {
    if(!tile)
        return -EINVAL;
    return capture_split_stage(stage, view, work, opaque, cutout, fog_rgba, NULL, tile);
}
