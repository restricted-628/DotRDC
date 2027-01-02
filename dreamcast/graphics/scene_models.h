#ifndef DOTR_SCENE_MODELS_H
#define DOTR_SCENE_MODELS_H

#include "practice_model_draw.h"
#include "dreamcast/battle_stage.h"

typedef struct {
    dotr_field_packet_buffer_t opaque, cutout, ordered;
    float gs_origin_x, gs_origin_y;
    uint8_t fog_rgba[4];
    bool has_fog;
} dotr_scene_model_frame_t;

static inline bool dotr_scene_spans_valid(const dotr_scene_model_frame_t *frame) {
    const dotr_field_packet_buffer_t *const spans[] = {&frame->opaque, &frame->cutout, &frame->ordered};
    for(unsigned i = 0; i < sizeof(spans) / sizeof(*spans); ++i) {
        const uintptr_t lo = (uintptr_t)spans[i]->packets;
        const size_t capacity = spans[i]->capacity;
        if(!lo || ((lo | spans[i]->bytes | capacity) & 31u) || capacity > UINTPTR_MAX - lo ||
           spans[i]->bytes > capacity)
            return false;
        for(unsigned j = 0; j < i; ++j) {
            const uintptr_t other = (uintptr_t)spans[j]->packets;
            if(lo < other + spans[j]->capacity && other < lo + capacity)
                return false;
        }
    }
    return true;
}

typedef int (*dotr_scene_special_t)(void *context, const dotr_stage_draw_t *draw,
                                    const dotr_practice_draw_view_t *view,
                                    dotr_scene_model_frame_t *frame);

typedef struct {
    uint16_t count;
    int16_t box[6];
    const uint8_t *shade_back;
    const dotr_surface_groups_t *surface_groups;
} dotr_scene_surface_t;

typedef struct {
    const dotr_practice_model_draw_t *slots[84];
    const dotr_scene_surface_t *arena; /* Indexed by slot for the matching field only. */
    dotr_practice_model_work_t *work;
    dotr_scene_special_t special;
    uint32_t surface_slots; /* Route selected large stage surfaces to special. */
    void *context;
} dotr_scene_models_t;

/* Main and mirror cameras share only immutable, joint-local data. */
int dotr_scene_bind_surface(dotr_practice_model_state_t *state, const dotr_scene_surface_t *mesh);

/* Append a prepared slot to a private scene under construction. Discard
 * the scene on failure. Display uses 16 lines of inset; a reflection uses 0. */
int dotr_scene_append_prepared(dotr_scene_model_frame_t *frame, dotr_practice_model_state_t *state,
    const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
    const float *position, const int *rotation, float viewport_y);

/* Capture once with all slots admitted and the view applied. Callers own
 * material/texture leases until the last ticket. On failure, discard the
 * incomplete capture; the game clock may already have advanced. */
int dotr_scene_capture_map(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models);
int dotr_scene_capture_late_stones(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models);
int dotr_scene_capture_map_view(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models,
                                dotr_practice_draw_view_t *view);
int dotr_scene_capture_battle(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models);

#endif
