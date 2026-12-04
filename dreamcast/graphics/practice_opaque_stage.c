#include "practice_opaque_stage.h"
#include "field_stage_models.h"

#include <errno.h>
#include <string.h>

typedef struct {
    const dotr_practice_draw_view_t *view;
    dotr_practice_model_work_t *work;
    void *packets;
    size_t capacity, used;
    uint8_t fog_rgba[4];
    bool fog_set;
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

static int append_model(opaque_frame_t *frame, const dotr_practice_model_state_t *state,
                        const float position[3], const int rotation[3]) {
    const size_t before = frame->used;
    int status = dotr_practice_opaque_append(state, frame->view, position, rotation,
                                             frame->work, 16.0f, frame->packets,
                                             frame->capacity, &frame->used);
    if(status < 0 || frame->used == before)
        return status;

    const uint8_t *fog = state->lighting.light.fog_rgba;
    if(frame->fog_set && memcmp(frame->fog_rgba, fog, sizeof(frame->fog_rgba)))
        return -ENOTSUP;
    memcpy(frame->fog_rgba, fog, sizeof(frame->fog_rgba));
    frame->fog_set = true;
    return 0;
}

int dotr_practice_capture_opaque_stage(const dotr_practice_opaque_stage_t *stage,
                                       const dotr_practice_draw_view_t *view,
                                       dotr_practice_model_work_t *work,
                                       void *packets, size_t capacity, size_t *written,
                                       uint8_t fog_rgba[4]) {
    if(!stage || !view || !work || !packets || !written || !fog_rgba || *written > capacity)
        return -EINVAL;

    dotr_field_placement_t cells[DOTR_FIELD_CAPACITY];
    const int cells_count = dotr_duel_capture_base_field(cells, DOTR_FIELD_CAPACITY);
    if(cells_count < 0)
        return -ENOTSUP;
    for(int i = 0; i < cells_count; ++i) {
        const unsigned slot = cells[i].model_slot;
        if(slot < 74 || slot >= 74 + DOTR_PRACTICE_TERRAIN_TYPES || cells[i].height > 0)
            return -ENOTSUP;
        if(!slot_matches(stage->terrain[slot - 74], slot))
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

    const int stage_visible = dotr_duel_prepare_retained_stage();
    if(stage_visible <= 0)
        return stage_visible < 0 ? -ENOTSUP : 0;
    if(!cells_count && !model_count)
        return 0;

    opaque_frame_t frame = {
        .view = view, .work = work, .packets = packets, .capacity = capacity, .used = *written,
    };
    int status;

    for(int i = 0; i < cells_count;) {
        const unsigned slot = cells[i].model_slot;
        dotr_practice_model_state_t state;
        status = dotr_practice_model_capture(&state, stage->terrain[slot - 74], view, work);
        if(status < 0)
            return status;
        do {
            status = append_model(&frame, &state, cells[i].position, NULL);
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
    *written = frame.used;
    if(frame.fog_set)
        memcpy(fog_rgba, frame.fog_rgba, sizeof(frame.fog_rgba));
    return 0;
}
