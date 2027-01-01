#include "practice_opaque_stage.h"
#include "replay_copy.h"
#include "field_stage_models.h"
#include "practice_projection.h"
#include "retained_surface.h"

#include <errno.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const dotr_practice_draw_view_t *view;
    dotr_practice_model_work_t *work;
    const dotr_retained_draw_inputs_t *static_inputs;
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

struct dotr_practice_stage_cache {
    dotr_practice_draw_view_t view;
    dotr_field_placement_t cells[DOTR_FIELD_CAPACITY];
    dotr_stage_model_placement_t models[DOTR_STAGE_MODEL_CAPACITY];
    /* Boundaries in immutable draw order; model excludes raised sides. */
    struct { size_t op, pt, model; } edge[DOTR_FIELD_CAPACITY + 1];
    dotr_retained_draw_inputs_t inputs[DOTR_PRACTICE_MAX_OPAQUE_BINDINGS];
    int cell_count, model_count;
    bool observed, selected_active, fog_set;
    unsigned borrowers;
    void *storage;
    dotr_world_base_t packets;
    uint8_t fog[4];
};

dotr_practice_stage_cache_t *dotr_practice_stage_cache_create(void) {
    return calloc(1, sizeof(dotr_practice_stage_cache_t));
}

void dotr_practice_stage_cache_destroy(dotr_practice_stage_cache_t *cache) {
    if(!cache)
        return;
    assert(!cache->borrowers);
    free(cache->storage);
    free(cache);
}

void dotr_practice_base_release(dotr_practice_base_loan_t *loan) {
    if(loan->owner) {
        assert(loan->owner->borrowers);
        --loan->owner->borrowers;
        *loan = (dotr_practice_base_loan_t){0};
    }
}

static bool same_cell(const dotr_field_placement_t *a, const dotr_field_placement_t *b) {
    return a->model_slot == b->model_slot && a->height == b->height &&
           memcmp(a->position, b->position, 3 * sizeof(float)) == 0;
}

static bool same_placements(const dotr_practice_stage_cache_t *cache,
                            const dotr_practice_draw_view_t *view,
                            const dotr_field_placement_t *cells, int cell_count,
                            const dotr_stage_model_placement_t *models, int model_count,
                            const dotr_field_selection_t *chosen, unsigned *order) {
    const int total = cell_count + !!chosen->active;
    if(!cache->observed || cache->cell_count != total || cache->model_count != model_count ||
       memcmp(&cache->view, view, sizeof(*view)))
        return false;
    /* The game emits the selected cell first, then the rest grouped by
     * terrain. Only those two cursor positions can change order. */
    int pulled = -1;
    if(chosen->active) {
        for(int i=0; i<total; ++i)
            if(same_cell(&cache->cells[i], &chosen->placement)) {
                pulled = i;
                break;
            }
        if(pulled < 0) return false;
        order[0] = pulled;
    }
    int next = cache->selected_active;
    bool insert = cache->selected_active && pulled != 0;
    for(int i=0; i<cell_count; ++i) {
        if(next == pulled) ++next;
        unsigned *index = &order[i + !!chosen->active];
        if(next < total && same_cell(&cache->cells[next], &cells[i])) {
            *index = next++;
        } else if(insert && same_cell(cache->cells, &cells[i])) {
            *index = 0;
            insert = false;
        } else return false;
    }
    /* First observation has no packet boundaries yet. */
    if(!cache->storage)
        for(int i=0; i<total; ++i)
            if(order[i] != (unsigned)i) return false;
    for(int i = 0; i < model_count; ++i) {
        const dotr_stage_model_placement_t *a = &cache->models[i], *b = &models[i];
        if(a->slot != b->slot || a->use_position != b->use_position || a->use_rotation != b->use_rotation ||
           (a->use_position && memcmp(a->position, b->position, sizeof(a->position))) ||
           (a->use_rotation && memcmp(a->rotation, b->rotation, sizeof(a->rotation))))
            return false;
    }
    return true;
}

static bool capture_cache_inputs(dotr_practice_stage_cache_t *cache,
                                const dotr_practice_opaque_stage_t *stage,
                                unsigned visible, bool compare) {
    for(unsigned i = 0; i < DOTR_PRACTICE_MAX_OPAQUE_BINDINGS; ++i) {
        if(!(visible & (1u << i)))
            continue;
        const unsigned slot = model_slot(i);
        const dotr_practice_model_draw_t *model = stage_binding(stage, slot);
        if(!model)
            model = stage->terrain[slot - 74];
        dotr_retained_draw_inputs_t current;
        dotr_retained_draw_inputs_t *input = compare ? &current : &cache->inputs[i];
        memset(input, 0, sizeof(*input));
        if(!dotr_szmodel_capture_retained_draw(slot, input, &model->source) ||
           input->motion.kind != DOTR_MODEL_REST)
            return false;
        if(compare && memcmp(&cache->inputs[i], input, sizeof(*input)))
            return false;
    }
    return true;
}

static void borrow_base(dotr_practice_stage_cache_t *cache, dotr_practice_base_loan_t *loan,
                        const dotr_field_selection_t *chosen, dotr_practice_selected_tile_t *tile,
                        uint8_t fog[4], const unsigned *order) {
    ++cache->borrowers;
    *loan = (dotr_practice_base_loan_t){cache, cache->packets};
    *tile = (dotr_practice_selected_tile_t){.source = *chosen};
    if(chosen->active) {
        const unsigned i = order[0];
        tile->model_packets = (const uint8_t *)cache->storage + cache->edge[i].model;
        tile->model_bytes = cache->edge[i+1].op - cache->edge[i].model;
        tile->cutout_bytes = cache->edge[i+1].pt - cache->edge[i].pt;
    }
    /* Include the static stage prefix as the last range. On an unchanged
     * selection keep the ordinary one-call path for each list. */
    dotr_world_base_t *base = &loan->packets;
    const unsigned count = cache->cell_count;
    unsigned start = 0;
    for(unsigned i=1; i<=count+1; ++i) {
        if(i<=count && order[i] == order[i-1]+1) continue;
        if(i==count+1 && !start) break;
        const unsigned lo = order[start], hi = order[i-1]+1;
        dotr_board_run_t *r = &base->runs[base->run_count++];
        r->offset[0] = cache->edge[lo].op;
        r->offset[1] = cache->edge[lo].pt;
        r->bytes[0] = (hi>count ? base->opaque.bytes : cache->edge[hi].op) - r->offset[0];
        r->bytes[1] = (hi>count ? base->cutout.bytes : cache->edge[hi].pt) - r->offset[1];
        start = i;
    }
    if(cache->fog_set)
        memcpy(fog, cache->fog, sizeof(cache->fog));
}

static unsigned slot_index(unsigned slot) {
    return slot >= 74 ? slot - 74 + DOTR_PRACTICE_OPAQUE_STAGE_MODELS :
           slot >= 5 ? slot - 5 + DOTR_PRACTICE_OPAQUE_BINDINGS : slot;
}

static unsigned slot_bit(unsigned slot) {
    return 1u << slot_index(slot);
}

static int prepare_model(opaque_frame_t *frame, dotr_practice_model_state_t *state,
                         const dotr_practice_model_draw_t *model) {
    if(!frame->static_inputs)
        return dotr_practice_model_capture(state, model, frame->view, frame->work);
    return dotr_practice_model_prepare(state, model, frame->view, frame->work,
                                      &frame->static_inputs[slot_index(model->asset->slot)]);
}

static int append_raised_sides(opaque_frame_t *frame, const pvr_poly_hdr_t *header,
                               const float position[3]) {
    if(!frame->raised_frustum_ready) {
        const dotr_model_view_t *view = &frame->view->view;
        matrix_t world_to_view;
        memcpy(world_to_view, view->world_to_view, sizeof(world_to_view));
        if(dotr_practice_projection(&frame->raised_frustum, &world_to_view,
                                     view->view_to_screen[0][0], view->view_to_screen[1][1],
                                     view->view_to_screen[2][0],
                                     view->view_to_screen[2][1] + 16.0f,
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
    /* Reserve a header but publish it only for a visible fan. The clipper
     * already stages and bounds each triangle before writing its output. */
    const size_t start = frame->opaque.bytes;
    const size_t space = frame->opaque.capacity - start;
    const size_t room = space > sizeof(*header) ? (space - sizeof(*header)) / sizeof(pvr_vertex_t) : 0;
    uint8_t *base = (uint8_t *)frame->opaque.packets + start;
    pvr_vertex_t *dst = (void *)(base + (room ? sizeof(*header) : 0));
    size_t count = 0;
    _Alignas(32) pvr_vertex_t input[3] = {
        {.flags = PVR_CMD_VERTEX, .y = top,    .argb = 0xff000000},
        {.flags = PVR_CMD_VERTEX, .y = bottom, .argb = 0xff000000},
        {.flags = PVR_CMD_VERTEX,               .argb = 0xff000000},
    };
    for(unsigned edge = 0; edge < 4; ++edge) {
        const unsigned a = edges[edge][0], b = edges[edge][1];
        input[0].x = input[1].x = x[a];
        input[0].z = input[1].z = z[a];
        input[2].x = x[b];
        input[2].z = z[b];
        input[2].y = bottom;
        for(unsigned triangle = 0; triangle < 2; ++triangle) {
            if(triangle) {
                input[1].x = x[b];
                input[1].z = z[b];
                input[2].y = top;
            }
            pvr_frustum_clip_result_t result;
            if(pvr_frustum_clip_triangle(dst + count, room - count, input,
                                         &frame->raised_frustum, 0, &result) < 0)
                return -errno;
            count += result.output_vertices;
        }
    }
    if(count) {
        memcpy(base, header, sizeof(*header));
        frame->opaque.bytes = start + sizeof(*header) + count * sizeof(*dst);
    }
    return 0;
}

static int append_model(opaque_frame_t *frame, const dotr_practice_model_state_t *state,
                        const float position[3], const int rotation[3]) {
    const size_t op_before = frame->opaque.bytes, pt_before = frame->cutout.bytes;
    int status;
    if(state->homogeneous) {
        /* The rotating cloud shell surrounds the eye. Even when every
         * corner is outside the view, a face can fill the screen. Keep
         * X,Y,W through clipping, then divide the surviving triangles. */
        status = dotr_practice_model_project(state, frame->view, position, rotation, frame->work);
        if(status <= 0) return status;
        dotr_scene_model_frame_t surface = {
            .opaque = frame->opaque, .cutout = frame->cutout,
            .ordered = {.packets = frame->opaque.packets},
        };
        if(!surface.cutout.packets) surface.cutout.packets = frame->opaque.packets;
        status = dotr_surface_packets_in_view(&frame->view->view, state->model, &frame->work->project,
                                              &surface, false, 0, NULL, 0, NULL, 16.f);
        if(status < 0) return status;
        frame->opaque.bytes = surface.opaque.bytes;
        frame->cutout.bytes = surface.cutout.bytes;
    } else {
        status = dotr_practice_opaque_append_split(state, frame->view, position, rotation,
                                                    frame->work, 16.0f, &frame->opaque,
                                                    frame->cutout.packets ? &frame->cutout : NULL);
    }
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
                        const dotr_field_placement_t *cell, size_t *model_start) {
    if(cell->height > 0) {
        int status = append_raised_sides(frame, side_header, cell->position);
        if(status < 0)
            return status;
    }
    if(model_start) *model_start = frame->opaque.bytes;
    return append_model(frame, state, cell->position, NULL);
}

static int append_stage_models(opaque_frame_t *frame, const dotr_practice_opaque_stage_t *stage,
                               const dotr_stage_model_placement_t *models, int count) {
    for(int i = 0; i < count;) {
        const unsigned slot = models[i].slot;
        dotr_practice_model_state_t state;
        int status = prepare_model(frame, &state, stage_binding(stage, slot));
        if(status < 0)
            return status;
        do {
            /* Ring segments also straddle the screen edge on a low camera. */
            state.homogeneous = slot <= 2;
            const dotr_stage_model_placement_t *draw = &models[i++];
            status = append_model(frame, &state, draw->use_position ? draw->position : NULL,
                                  draw->use_rotation ? draw->rotation : NULL);
            if(status < 0)
                return status;
        } while(i < count && models[i].slot == slot);
    }
    return 0;
}

static int capture_stage(const dotr_practice_opaque_stage_t *stage,
                          const dotr_practice_draw_view_t *view,
                          dotr_practice_model_work_t *work,
                          void *packets, size_t capacity, size_t *written,
                          uint8_t fog_rgba[4], dotr_field_selection_t *selection,
                          dotr_field_packet_buffer_t *cutout, dotr_practice_selected_tile_t *tile,
                          dotr_practice_stage_cache_t *cache, dotr_practice_base_loan_t *loan) {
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
    unsigned visible = 0;
    for(int i = 0; i < cells_count; ++i) {
        if(!terrain_binding(stage, cells[i].model_slot))
            return -ENODATA;
        visible |= slot_bit(cells[i].model_slot);
    }
    const dotr_practice_model_draw_t *selected_model = NULL;
    if(chosen.active) {
        selected_model = terrain_binding(stage, chosen.placement.model_slot);
        if(!selected_model)
            return -ENODATA;
        visible |= slot_bit(chosen.placement.model_slot);
    }

    dotr_stage_model_placement_t models[DOTR_STAGE_MODEL_CAPACITY];
    const int model_count = dotr_duel_capture_stage_models(models);
    /* The board precedes the animated stage (slot 2) and the moving
     * leader bases (5/6). A live suffix must not invalidate the tiles,
     * and no later draw may move ahead of it in either list. */
    int prefix = 0;
    for(int i = 0; i < model_count; ++i) {
        const unsigned slot = models[i].slot;
        if(!slot_matches(stage_binding(stage, slot), slot))
            return -ENODATA;
        if(i == prefix && slot < 2) {
            visible |= slot_bit(slot);
            ++prefix;
        }
    }

    opaque_frame_t frame = {
        .view = view, .work = work, .opaque = {packets, capacity, *written},
    };
    if(cutout)
        frame.cutout = *cutout;
    int status;
    dotr_practice_selected_tile_t selected = {.source = chosen};
    bool publish = false, reuse = false;
    unsigned order[DOTR_FIELD_CAPACITY+1];
    const unsigned total = cells_count + !!chosen.active;
    if(total > DOTR_FIELD_CAPACITY) return -EOVERFLOW;
    order[total] = total;
    if(cache && loan && tile && cutout && !*written && !cutout->bytes && visible) {
        /* Stage capture above applies the original draw-time color preamble
         * once even on a cache hit. The static asset lease owns all headers. */
        const bool same = same_placements(cache, view, cells, cells_count, models, prefix, &chosen, order) &&
                          capture_cache_inputs(cache, stage, visible, true);
        if(same && cache->storage && cache->packets.opaque.bytes <= capacity &&
           cache->packets.cutout.bytes <= cutout->capacity) {
            reuse = true;
            frame.fog_set = cache->fog_set;
            memcpy(frame.fog_rgba, cache->fog, sizeof(frame.fog_rgba));
            goto live_models;
        }
        if(!cache->borrowers) {
            publish = same && !cache->storage;
            if(!same) {
                free(cache->storage);
                cache->storage = NULL;
                cache->observed = capture_cache_inputs(cache, stage, visible, false);
                if(cache->observed) {
                    memcpy(&cache->view, view, sizeof(*view));
                    memcpy(cache->cells + !!chosen.active, cells, cells_count * sizeof(*cells));
                    memcpy(cache->models, models, prefix * sizeof(*models));
                    cache->cell_count = total;
                    cache->model_count = prefix;
                    cache->selected_active = !!chosen.active;
                    if(chosen.active)
                        cache->cells[0] = chosen.placement;
                }
            }
            /* The observation already captured this frame's placement, lighting
             * and motion for every static binding, including the cursor tile. */
            if(cache->observed)
                frame.static_inputs = cache->inputs;
        }
    }

    if(!selection && !tile) {
        const int stage_visible = dotr_duel_prepare_retained_stage();
        if(stage_visible <= 0)
            return stage_visible < 0 ? -ENOTSUP : 0;
    }

    if(publish && selected_model) cache->edge[0].op = cache->edge[0].pt = 0;
    if(selected_model) {
        dotr_practice_model_state_t state;
        status = prepare_model(&frame, &state, selected_model);
        if(status < 0)
            return status;
        if(chosen.placement.height > 0) {
            status = append_raised_sides(&frame, &stage->raised_sides, chosen.placement.position);
            if(status < 0)
                return status;
        }
        const size_t op = frame.opaque.bytes, pt = frame.cutout.bytes;
        if(publish) cache->edge[0].model = op;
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
        status = prepare_model(&frame, &state, stage->terrain[slot - 74]);
        if(status < 0)
            return status;
        do {
            const unsigned at = i + !!chosen.active;
            if(publish) {
                cache->edge[at].op = frame.opaque.bytes;
                cache->edge[at].pt = frame.cutout.bytes;
            }
            status = append_tile(&frame, &stage->raised_sides, &state, &cells[i],
                                 publish ? &cache->edge[at].model : NULL);
            if(status < 0)
                return status;
            ++i;
        } while(i < cells_count && cells[i].model_slot == slot);
    }
    if(publish) {
        cache->edge[total].op = frame.opaque.bytes;
        cache->edge[total].pt = frame.cutout.bytes;
    }
    status = append_stage_models(&frame, stage, models, prefix);
    if(status < 0)
        return status;
    /* Wait for consecutive matching inputs before allocating packet backing.
     * Moving views and actively animated stages stay on the scratch path. */
    if(publish && frame.opaque.bytes <= SIZE_MAX - frame.cutout.bytes) {
        const size_t used = frame.opaque.bytes + frame.cutout.bytes;
        uint8_t *storage = used ? aligned_alloc(32, used) : NULL;
        if(storage) {
            dotr_replay_copy(storage, frame.opaque.packets, frame.opaque.bytes);
            dotr_replay_copy(storage + frame.opaque.bytes, frame.cutout.packets, frame.cutout.bytes);
            cache->storage = storage;
            cache->packets = (dotr_world_base_t){
                .opaque = {storage, frame.opaque.bytes},
                .cutout = {storage + frame.opaque.bytes, frame.cutout.bytes},
            };
            cache->fog_set = frame.fog_set;
            memcpy(cache->fog, frame.fog_rgba, sizeof(cache->fog));
            reuse = true;
        }
    }

live_models:
    frame.static_inputs = NULL;
    if(reuse) {
        /* stage_frame moves the opaque start past the reserved bytes,
         * but charges the cached cutout at the far end. Keep both live
         * extents relative to those same starts, including on first use. */
        frame.opaque.bytes = cache->packets.opaque.bytes;
        frame.cutout.bytes = 0;
        frame.cutout.capacity -= cache->packets.cutout.bytes;
    }
    status = append_stage_models(&frame, stage, models + prefix, model_count - prefix);
    if(status < 0)
        return status;
    if(reuse) {
        frame.opaque.bytes -= cache->packets.opaque.bytes;
        borrow_base(cache, loan, &chosen, tile, fog_rgba, order);
    }
    *written = frame.opaque.bytes;
    if(cutout)
        cutout->bytes = frame.cutout.bytes;
    if(frame.fog_set)
        memcpy(fog_rgba, frame.fog_rgba, sizeof(frame.fog_rgba));
    if(selection)
        *selection = chosen;
    if(tile && !reuse)
        *tile = selected;
    return 0;
}

int dotr_practice_capture_opaque_stage(const dotr_practice_opaque_stage_t *stage,
                                       const dotr_practice_draw_view_t *view,
                                       dotr_practice_model_work_t *work,
                                       void *packets, size_t capacity, size_t *written,
                                       uint8_t fog_rgba[4]) {
    return capture_stage(stage, view, work, packets, capacity, written, fog_rgba, NULL, NULL, NULL,
                         NULL, NULL);
}

int dotr_practice_capture_selected_stage(const dotr_practice_opaque_stage_t *stage,
                                         const dotr_practice_draw_view_t *view,
                                         dotr_practice_model_work_t *work,
                                         void *packets, size_t capacity, size_t *written,
                                         uint8_t fog_rgba[4], dotr_field_selection_t *selection) {
    if(!selection)
        return -EINVAL;
    return capture_stage(stage, view, work, packets, capacity, written, fog_rgba, selection, NULL, NULL,
                         NULL, NULL);
}


static int capture_split_stage(const dotr_practice_opaque_stage_t *stage,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      dotr_field_packet_buffer_t *opaque,
                                      dotr_field_packet_buffer_t *cutout,
                                      uint8_t fog_rgba[4], dotr_field_selection_t *selection,
                               dotr_practice_selected_tile_t *tile,
                               dotr_practice_stage_cache_t *cache, dotr_practice_base_loan_t *loan) {
    if(!opaque || !cutout || (!selection && !tile) || !opaque->packets || !cutout->packets ||
       cutout->bytes > cutout->capacity || (((uintptr_t)cutout->packets | cutout->bytes) & 31u))
        return -EINVAL;
    const uintptr_t a = (uintptr_t)opaque->packets, b = (uintptr_t)cutout->packets;
    if(a <= b ? b - a < opaque->capacity : a - b < cutout->capacity)
        return -EINVAL;
    return capture_stage(stage, view, work, opaque->packets, opaque->capacity,
                         &opaque->bytes, fog_rgba, selection, cutout, tile, cache, loan);
}

int dotr_practice_capture_split_stage(const dotr_practice_opaque_stage_t *stage,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      dotr_field_packet_buffer_t *opaque,
                                      dotr_field_packet_buffer_t *cutout,
                                      uint8_t fog_rgba[4], dotr_field_selection_t *selection) {
    if(!selection)
        return -EINVAL;
    return capture_split_stage(stage, view, work, opaque, cutout, fog_rgba, selection, NULL, NULL, NULL);
}

int dotr_practice_capture_tint_stage(const dotr_practice_opaque_stage_t *stage,
                                     const dotr_practice_draw_view_t *view,
                                     dotr_practice_model_work_t *work,
                                     dotr_field_packet_buffer_t *opaque,
                                     dotr_field_packet_buffer_t *cutout,
                                     uint8_t fog_rgba[4], dotr_practice_selected_tile_t *tile,
                                     dotr_practice_stage_cache_t *cache, dotr_practice_base_loan_t *loan) {
    if(!tile)
        return -EINVAL;
    return capture_split_stage(stage, view, work, opaque, cutout, fog_rgba, NULL, tile, cache, loan);
}
