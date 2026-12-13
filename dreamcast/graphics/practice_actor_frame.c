#include "practice_actor_frame.h"
#include "practice_actor_atlas.h"

#include <errno.h>
#include <string.h>

/* Read the original live texture state before the temporary draw setup is
 * unwound. The retained motion snapshot supplies the pointer-free clock. */
extern int8_t SzModel_GetAnim(int slot);
extern int SzModel_GetPauseFlag(int slot);
extern int SzModel_GetStoneFlag(int slot);
extern int func_001A23B0(float value);

enum { FORCED_DEPTH = 0xfffff6 };

typedef struct {
    dotr_practice_actor_frame_t *frame;
    const dotr_practice_draw_view_t *view;
    dotr_practice_model_work_t *work;
    const uint8_t *scene_fog;
    dotr_field_packet_buffer_t opaque, cutout, sorted;
    const dotr_field_packet_buffer_t *coverage;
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
    const unsigned i = dotr_practice_actor_index(slot);
    if(i == DOTR_PRACTICE_ACTOR_COUNT || flags != (0x80000000u | FORCED_DEPTH))
        return -ENOTSUP;
    if(frame->visited & (1u << i))
        return -EALREADY;
    frame->visited |= 1u << i;

    const dotr_practice_actor_view_t *assets;
    dotr_practice_actor_slot_t *owner = frame->owner[i];
    if(!owner)
        return -ENODATA;
    int result = dotr_practice_actor_slot_acquire(owner, capture->medium, &assets, &frame->lease[i]);
    if(result < 0)
        return result;
    if(assets->slot != slot)
        return -ESTALE;
    const dotr_practice_actor_mesh_t *mesh = dotr_practice_actor_slot_mesh(owner, frame->lease[i]);
    const dotr_practice_model_draw_t *draw = dotr_practice_actor_mesh_draw(mesh);
    if(!draw)
        return -ENODATA;

    dotr_duel_unit_filter_t filter;
    if(!dotr_szmodel_capture_unit_filter(slot, &filter))
        return -ENODATA;

    dotr_practice_model_state_t model;
    result = dotr_practice_model_capture(&model, draw, capture->view, capture->work);
    if(result < 0 || model.lighting.suppress_base_draw)
        return result;

    uint8_t views[2] = {0};
    const dotr_actor_texture_plan_t *texture = assets->plan->animation;
    if(texture) {
        const unsigned clip = (unsigned)SzModel_GetAnim(slot);
        const float motion_frame = model.motion.kind == DOTR_MODEL_REST ? -1.0f : model.motion.time[0];
        const bool paused_or_stoned = SzModel_GetPauseFlag(slot) || SzModel_GetStoneFlag(slot);
        bool animated;
        result = dotr_practice_actor_slot_texture_draw(owner, frame->lease[i], clip,
            (uint32_t)func_001A23B0(motion_frame), paused_or_stoned, &animated, views);
        if(result < 0)
            return result;
        if(animated) {
            model.model = dotr_practice_actor_mesh_animated_draw(mesh);
            if(!model.model)
                return -ENODATA;
        }
    }

    const dotr_practice_light_state_t *light = &model.lighting.light;
    dotr_field_packet_buffer_t *target = &capture->opaque;
    dotr_field_packet_buffer_t *cutout = &capture->cutout;
    if(draw->has_blend || draw->has_cutout) {
        /* An opaque RTT would fill punched holes and flatten translucent
         * layers. Apply the selected-unit gain on surviving fragments. */
        static const uint8_t nominal[] = {128, 128, 128, 128};
        dotr_field_mixed_t mixed = {0};
        if((light->depth_fog || light->height_fog) &&
           memcmp(capture->scene_fog, light->fog_rgba, 3))
            return -ENOTSUP;
        if(filtered(&filter)) {
            if(filter.overlay_mode != 1 || !filter.overlay_raw_alpha || filter.composite_mode ||
               memcmp(filter.composite_rgba, nominal, sizeof(nominal)))
                return -ENOTSUP;
            for(unsigned c = 0; c < 3; ++c) {
                unsigned value = (filter.overlay_rgb[c] * filter.overlay_alpha) >> 7;
                mixed.additive = (mixed.additive << 8) | (value > 255 ? 255 : value);
            }
        }
        if(assets->plan->secondary) {
            result = dotr_actor_sheet_view(&mixed, assets->plan, views[0]);
            if(result < 0)
                return result;
        }
        result = dotr_practice_model_project(&model, capture->view, position, rotation, capture->work);
        if(result <= 0)
            return result;
        return dotr_retained_field_emit_mixed(&model.model->mesh, capture->work->project.vertices,
            capture->work->project.accepted, model.model->materials, 16.0f, &mixed, target,
            cutout, &capture->sorted);
    }
    if(filtered(&filter)) {
        if(frame->count == DOTR_PRACTICE_ACTOR_TINTS)
            return -ENOSPC;
        const unsigned index = frame->count++;
        dotr_practice_actor_layer_t *layer = &frame->layer[index];
        layer->coverage = capture->coverage[index];
        layer->filter = filter;
        layer->depth = flags & 0x7fffffffu;
        memcpy(layer->fog_rgba, light->fog_rgba, sizeof(layer->fog_rgba));
        target = &layer->coverage;
        cutout = NULL;
    } else if((light->depth_fog || light->height_fog) &&
              memcmp(capture->scene_fog, light->fog_rgba, 3))
        return -ENOTSUP;
    if(texture && texture->atlas) {
        if(draw->has_cutout || draw->animated_cells)
            return -ENOTSUP;
        result = dotr_practice_model_project(&model, capture->view, position, rotation, capture->work);
        if(result <= 0)
            return result;
        return dotr_actor_atlas_emit(texture->atlas, views, &assets->plan->surface[texture->surface],
            &draw->mesh, capture->work->project.vertices, capture->work->project.accepted,
            draw->materials, 16.0f, target);
    }
    return dotr_practice_opaque_append_split(&model, capture->view, position, rotation,
        capture->work, 16.0f, target, cutout);
}

static bool buffers_disjoint(const dotr_field_packet_buffer_t *opaque,
                             const dotr_field_packet_buffer_t *cutout,
                             const dotr_field_packet_buffer_t *sorted,
                             const dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS]) {
    const dotr_field_packet_buffer_t *all[] = {opaque, cutout, sorted, &coverage[0], &coverage[1]};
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
    dotr_practice_actor_slot_t *const actors[DOTR_PRACTICE_ACTOR_COUNT],
    uint32_t medium, const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
    const uint8_t scene_fog[4], dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout,
    dotr_field_packet_buffer_t *sorted,
    const dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS]) {
    if(!frame || !actors || !medium || !view || !work || !scene_fog || !opaque || !cutout || !coverage ||
       !sorted || !buffers_disjoint(opaque, cutout, sorted, coverage))
        return -EINVAL;
    if(frame->captured)
        return -EBUSY;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i)
        frame->owner[i] = actors[i];
    actor_capture_t capture = {
        .frame = frame, .view = view, .work = work, .scene_fog = scene_fog,
        .opaque = *opaque, .cutout = *cutout, .sorted = *sorted, .coverage = coverage, .medium = medium,
    };
    frame->captured = true;
    const int result = dotr_duel_capture_units(capture_unit, &capture);
    if(result != 0)
        return result == -EAGAIN ? -EBUSY : result < 0 ? result : -EIO;
    opaque->bytes = capture.opaque.bytes;
    cutout->bytes = capture.cutout.bytes;
    sorted->bytes = capture.sorted.bytes;
    return result;
}

int dotr_practice_actor_frame_retire(dotr_practice_actor_frame_t *frame) {
    if(!frame)
        return -EINVAL;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i) {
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
