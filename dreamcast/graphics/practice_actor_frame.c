#include "practice_actor_frame.h"

#include <errno.h>
#include <string.h>

/* Read the original live texture state before the temporary draw setup is
 * unwound. The retained motion snapshot supplies the pointer-free clock. */
extern int8_t SzModel_GetAnim(int slot);
extern int SzModel_GetPauseFlag(int slot);
extern int SzModel_GetStoneFlag(int slot);
extern int func_001A23B0(float value);

enum { FIRST_BOARD_ACTOR = 30, FORCED_DEPTH = 0xfffff6 };

typedef struct {
    dotr_practice_actor_frame_t *frame;
    const dotr_practice_draw_view_t *view;
    dotr_practice_model_work_t *work;
    const uint8_t *scene_fog;
    dotr_field_packet_buffer_t opaque, cutout;
    uint32_t medium;
} actor_capture_t;

static bool filtered(const dotr_duel_unit_filter_t *filter) {
    static const uint8_t nominal[] = {128, 128, 128, 128};
    return (filter->overlay_mode && filter->overlay_raw_alpha) || filter->composite_mode ||
           memcmp(filter->composite_rgba, nominal, sizeof(nominal));
}

static int capture_unit(void *context, unsigned slot, const float position[3],
                         const int rotation[3], uint32_t flags) {
    actor_capture_t *capture = context;
    dotr_practice_actor_frame_t *frame = capture->frame;
    const unsigned i = slot - FIRST_BOARD_ACTOR;
    if(i >= DOTR_PRACTICE_ACTOR_BANK_SLOTS || flags != (0x80000000u | FORCED_DEPTH))
        return -ENOTSUP;
    if(frame->visited & (1u << i))
        return -EALREADY;
    frame->visited |= 1u << i;
    frame->order[frame->count++] = i;

    const dotr_practice_actor_view_t *assets;
    dotr_practice_actor_slot_t *owner = frame->owner[i];
    if(!owner)
        return -ENODATA;
    int result = dotr_practice_actor_slot_acquire(owner, capture->medium, &assets, &frame->lease[i]);
    if(result < 0)
        return result;
    if(assets->plan->slot != slot)
        return -ESTALE;
    const dotr_practice_actor_mesh_t *mesh = dotr_practice_actor_slot_mesh(owner, frame->lease[i]);
    const dotr_practice_model_draw_t *draw = dotr_practice_actor_mesh_draw(mesh);
    if(!draw)
        return -ENODATA;

    dotr_practice_actor_layer_t *layer = &frame->layer[i];
    if(!dotr_szmodel_capture_unit_filter(slot, &layer->filter))
        return -ENODATA;

    dotr_practice_model_state_t model;
    result = dotr_practice_model_capture(&model, draw, capture->view, capture->work);
    if(result < 0 || model.lighting.suppress_base_draw)
        return result;

    if(assets->plan->animation) {
        const unsigned clip = (unsigned)SzModel_GetAnim(slot);
        const float motion_frame = model.motion.kind == DOTR_MODEL_REST ? -1.0f : model.motion.time[0];
        const bool paused_or_stoned = SzModel_GetPauseFlag(slot) || SzModel_GetStoneFlag(slot);
        bool animated;
        result = dotr_practice_actor_slot_texture_draw(owner, frame->lease[i], clip,
            (uint32_t)func_001A23B0(motion_frame), paused_or_stoned, &animated);
        if(result < 0)
            return result;
        if(animated) {
            model.model = dotr_practice_actor_mesh_animated_draw(mesh);
            if(!model.model)
                return -ENODATA;
        }
    }

    const dotr_practice_light_state_t *light = &model.lighting.light;
    if(filtered(&layer->filter)) {
        if(draw->has_cutout)
            return -ENOTSUP;
        layer->depth = flags & 0x7fffffffu;
        memcpy(layer->fog_rgba, light->fog_rgba, sizeof(layer->fog_rgba));
        return dotr_practice_opaque_append_split(&model, capture->view, position, rotation,
            capture->work, 16.0f, &layer->coverage, NULL);
    }

    if((light->depth_fog || light->height_fog) &&
       memcmp(capture->scene_fog, light->fog_rgba, 3))
        return -ENOTSUP;
    return dotr_practice_opaque_append_split(&model, capture->view, position, rotation,
        capture->work, 16.0f, &capture->opaque, &capture->cutout);
}

static bool buffers_disjoint(const dotr_field_packet_buffer_t *opaque,
                             const dotr_field_packet_buffer_t *cutout,
                             const dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_BANK_SLOTS]) {
    const dotr_field_packet_buffer_t *all[] = {opaque, cutout, &coverage[0], &coverage[1]};
    for(unsigned i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        const dotr_field_packet_buffer_t *buffer = all[i];
        const uintptr_t start = (uintptr_t)buffer->packets;
        if(!start || ((start | buffer->bytes | buffer->capacity) & 31u) || !buffer->capacity ||
           buffer->capacity > UINTPTR_MAX - start || buffer->bytes > buffer->capacity)
            return false;
        for(unsigned j = 0; j < i; ++j) {
            const uintptr_t other = (uintptr_t)all[j]->packets;
            if(start < other + all[j]->capacity && other < start + buffer->capacity)
                return false;
        }
    }
    return !coverage[0].bytes && !coverage[1].bytes;
}

int dotr_practice_actor_frame_capture(dotr_practice_actor_frame_t *frame,
    dotr_practice_actor_slot_t *const actors[DOTR_PRACTICE_ACTOR_BANK_SLOTS],
    uint32_t medium, const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
    const uint8_t scene_fog[4], dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout,
    const dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_BANK_SLOTS]) {
    if(!frame || !actors || !medium || !view || !work || !scene_fog || !opaque || !cutout || !coverage ||
       !buffers_disjoint(opaque, cutout, coverage))
        return -EINVAL;
    if(frame->captured || frame->lease[0] || frame->lease[1])
        return -EBUSY;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_BANK_SLOTS; ++i) {
        frame->owner[i] = actors[i];
        frame->layer[i].coverage = coverage[i];
    }
    actor_capture_t capture = {
        .frame = frame, .view = view, .work = work, .scene_fog = scene_fog,
        .opaque = *opaque, .cutout = *cutout, .medium = medium,
    };
    frame->captured = true;
    const int result = dotr_duel_capture_units(capture_unit, &capture);
    if(result != 0)
        return result == -EAGAIN ? -EBUSY : result < 0 ? result : -EIO;
    opaque->bytes = capture.opaque.bytes;
    cutout->bytes = capture.cutout.bytes;
    return result;
}

int dotr_practice_actor_frame_retire(dotr_practice_actor_frame_t *frame) {
    if(!frame)
        return -EINVAL;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_BANK_SLOTS; ++i) {
        if(!frame->lease[i])
            continue;
        const int result = dotr_practice_actor_slot_release(frame->owner[i], frame->lease[i]);
        if(result < 0)
            return result;
        frame->lease[i] = 0;
    }
    *frame = (dotr_practice_actor_frame_t){0};
    return 0;
}
