#include "practice_world_frame.h"
#include "practice_actor_game.h"

#include <errno.h>
#include <string.h>

extern int8_t SzGame_InqAutoBlur(void);

static int refuse(dotr_practice_world_frame_t *frame, int status) {
    frame->failure = status == -EAGAIN ? -EBUSY : status < 0 ? status : -EIO;
    return frame->failure;
}

static bool buffers_valid(const dotr_practice_frame_buffers_t *buffers) {
    const dotr_practice_frame_buffer_t all[] = {
        buffers->lists[DOTR_WORLD_OPAQUE], buffers->lists[DOTR_WORLD_CUTOUT],
        buffers->lists[DOTR_WORLD_ORDERED_FIELD], buffers->lists[DOTR_WORLD_SORTED_WORLD],
        buffers->lists[DOTR_WORLD_ORDERED_UI], buffers->tint, buffers->preview_opaque, buffers->preview_cutout,
        buffers->actor_coverage[0], buffers->actor_coverage[1],
    };
    for(unsigned i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        const uintptr_t lo = (uintptr_t)all[i].packets;
        const size_t bytes = all[i].capacity;
        if(!lo || !bytes || ((lo | bytes) & 31u) || bytes > UINTPTR_MAX - lo)
            return false;
        for(unsigned j = 0; j < i; ++j) {
            const uintptr_t other = (uintptr_t)all[j].packets;
            if(lo < other + all[j].capacity && other < lo + bytes)
                return false;
        }
    }
    return true;
}

#if defined(DOTR_DREAMCAST_PRACTICE_C612) || defined(DOTR_DREAMCAST_PRACTICE_C500)
extern int SzEffect_IsUse2(int group, int card);
#endif

static void borrow_ordered_packets(dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS]) {
    dotr_field_packet_buffer_t *opaque = &spans[DOTR_WORLD_OPAQUE];
    dotr_field_packet_buffer_t *field = &spans[DOTR_WORLD_ORDERED_FIELD];
    uint8_t *const opaque_base = opaque->packets;
    if(opaque->bytes >= opaque->capacity || field->bytes > field->capacity)
        return;
    const size_t unused = opaque->capacity - opaque->bytes;
    if(opaque_base + opaque->capacity != field->packets ||
       field->capacity > SIZE_MAX - unused)
        return;
    /* Actor capture is the last opaque writer. Move only the existing
     * field prefix before reserving any actor silhouettes. Stage offsets
     * are relative to this span; the combined TA budget does not change. */
    memmove(opaque_base + opaque->bytes, field->packets, field->bytes);
    field->packets = opaque_base + opaque->bytes;
    field->capacity += unused;
    opaque->capacity = opaque->bytes;
}

static int reserve_actor_tints(dotr_practice_world_frame_t *frame,
                               const dotr_practice_frame_buffer_t *scratch) {
    dotr_field_packet_buffer_t *field = &frame->stage.spans[DOTR_WORLD_ORDERED_FIELD];
    frame->actor_offset = field->bytes;
    size_t total = 0;
    for(unsigned i = 0; i < frame->actors.count; ++i) {
        dotr_practice_tint_t *tint = &frame->actor_tint[i];
        int status = dotr_practice_tint_prepare_actor(tint, &frame->actors.layer[i],
                                                      scratch->packets, scratch->capacity);
        if(status < 0)
            return status;
        if(tint->bytes > SIZE_MAX - total)
            return -ENOSPC;
        total += tint->bytes;
    }
    if(total)
        borrow_ordered_packets(frame->stage.spans);
    if(field->bytes > field->capacity || total > field->capacity - field->bytes)
        return -ENOSPC;
    field->bytes += total;
    return 0;
}

int dotr_practice_world_frame_begin(dotr_practice_world_frame_t *frame,
                                     const dotr_practice_frame_sources_t *sources,
                                     const dotr_practice_frame_buffers_t *buffers) {
    if(!frame || !sources || !buffers || !sources->scene || !sources->windows || !sources->cards ||
       !sources->card_scratch || !sources->model_scratch || !sources->effects || !sources->medium ||
       !buffers_valid(buffers))
        return -EINVAL;
    if(frame->retiring || frame->generation || frame->pending_cards ||
       sources->card_scratch->bank || frame->cards.media)
        return -EBUSY;
    const unsigned blur_level = SzGame_InqAutoBlur();
    if(blur_level > 6)
        return -ERANGE;

    int status = dotr_practice_actor_game_service(sources->medium);
    if(status < 0 && status != -EAGAIN)
        return status;

    dotr_practice_scene_frame_t scene;
    status = dotr_practice_scene_acquire(sources->scene, sources->medium, &scene);
    if(status < 0)
        return status;
    frame->scene = sources->scene;
    frame->generation = scene.generation;
    frame->medium = sources->medium;
    frame->blur_level = blur_level;

    dotr_practice_draw_view_t view;
    status = dotr_practice_draw_capture_view(&view);
    if(status < 0)
        return refuse(frame, status);

    dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS];
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i)
        spans[i] = (dotr_field_packet_buffer_t){buffers->lists[i].packets, buffers->lists[i].capacity, 0};

    status = dotr_practice_stage_frame_capture_base(&frame->stage, &scene, &view, sources->model_scratch,
                       spans, buffers->tint.packets, buffers->tint.capacity);
    if(status < 0)
        return refuse(frame, status);

    status = dotr_practice_hud_frame_capture(&frame->hud, sources->windows, sources->medium,
                       &scene, sources->model_scratch, buffers->preview_opaque.packets,
                       buffers->preview_opaque.capacity, buffers->preview_cutout.packets,
                       buffers->preview_cutout.capacity);
    if(status < 0)
        return refuse(frame, status);

    status = dotr_practice_stage_frame_capture_after(&frame->stage, &scene, &view, sources->model_scratch);
    if(status < 0)
        return refuse(frame, status);
    dotr_practice_actor_slot_t *actors[DOTR_PRACTICE_ACTOR_COUNT];
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i)
        actors[i] = dotr_practice_actor_game_draw_slot(dotr_practice_actor_slots[i]);
    dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS];
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_TINTS; ++i) {
        coverage[i] = (dotr_field_packet_buffer_t){
            buffers->actor_coverage[i].packets, buffers->actor_coverage[i].capacity, 0,
        };
    }
    status = dotr_practice_actor_frame_capture(&frame->actors, actors, sources->medium, &view,
        sources->model_scratch, frame->stage.fog_rgba, &frame->stage.spans[DOTR_WORLD_OPAQUE],
        &frame->stage.spans[DOTR_WORLD_CUTOUT], &frame->stage.spans[DOTR_WORLD_SORTED_WORLD], coverage);
    if(status < 0)
        return refuse(frame, status);

    status = reserve_actor_tints(frame, &buffers->tint);
    if(status < 0)
        return refuse(frame, status);
    dotr_field_packet_buffer_t *field = &frame->stage.spans[DOTR_WORLD_ORDERED_FIELD];

#if defined(DOTR_DREAMCAST_PRACTICE_C612) || defined(DOTR_DREAMCAST_PRACTICE_C500)
    int large = SzEffect_IsUse2(0, 612) | SzEffect_IsUse2(0, 500);
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    large |= SzEffect_IsUse2(0, 523);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    large |= SzEffect_IsUse2(0, 509) | SzEffect_IsUse2(0, 547);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    large |= SzEffect_IsUse2(0, 518) | SzEffect_IsUse2(0, 533);
#endif
    if(large & 1)
        borrow_ordered_packets(frame->stage.spans);
#endif
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i)
        spans[i] = frame->stage.spans[i];
    dotr_duel_effect_cards_t *anchors = &sources->card_scratch->anchors;
    *anchors = (dotr_duel_effect_cards_t){0};
    frame->effect_palette = (dotr_duel_effect_palette_t){0};
    status = sources->effects(sources->effect_context, &scene, &view, sources->model_scratch,
                             frame->stage.spans, frame->stage.fog_rgba, anchors,
                             &frame->effect_palette, &frame->hud.media);
    if(status != 0)
        return refuse(frame, status);
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i) {
        const dotr_field_packet_buffer_t *span = &frame->stage.spans[i];
        if(span->packets != spans[i].packets || span->capacity != spans[i].capacity ||
           span->bytes < spans[i].bytes || span->bytes > span->capacity || (span->bytes & 31u))
            return refuse(frame, -EINVAL);
    }

    if(anchors->count && anchors->offset < spans[DOTR_WORLD_ORDERED_FIELD].bytes)
        return refuse(frame, -EINVAL);
    status = dotr_practice_cards_capture(sources->card_scratch, &frame->cards, sources->cards,
                                        frame->hud.media.bases, &view.view, sources->medium,
                                        sources->back_generation, field->packets, field->capacity, field->bytes);
    if(status < 0)
        return refuse(frame, status);
    frame->pending_cards = sources->card_scratch;
    const dotr_practice_frame_buffer_t *ui = &buffers->lists[DOTR_WORLD_ORDERED_UI];
    frame->ui = (dotr_field_packet_buffer_t){ui->packets, ui->capacity, 0};
    frame->join = (dotr_field_packet_buffer_t){0};
    if(sources->after) {
        if(ui->capacity < DOTR_PRACTICE_JOIN_BYTES)
            return refuse(frame, -ENOSPC);
        frame->join = (dotr_field_packet_buffer_t){
            (uint8_t *)ui->packets + ui->capacity - DOTR_PRACTICE_JOIN_BYTES, DOTR_PRACTICE_JOIN_BYTES, 0,
        };
        status = dotr_practice_cards_capture_join(frame->pending_cards, &frame->join);
        if(status < 0)
            return refuse(frame, status);
        if(status)
            frame->ui.capacity -= frame->join.capacity;
        else
            frame->join = (dotr_field_packet_buffer_t){0};
    }
    frame->after = sources->after;
    frame->captured = true;
    return 0;
}

int dotr_practice_world_frame_prepare(dotr_practice_world_frame_t *frame,
                                       const dotr_duel_card_skin_view_t backs[2],
                                       const pvr_render_ticket_t *preceding) {
    if(!frame || frame->retiring)
        return -EINVAL;
    if(frame->failure)
        return frame->failure;
    if(!frame->captured)
        return -EINVAL;
    if(frame->ready)
        return 0;

    int status;
    if(frame->pending_cards) {
        dotr_field_packet_buffer_t *field = &frame->stage.spans[DOTR_WORLD_ORDERED_FIELD];
        status = dotr_practice_cards_prepare(frame->pending_cards, frame->medium, backs, &field->bytes);
        if(status < 0)
            return status == -EAGAIN ? status : refuse(frame, status);
        frame->pending_cards = NULL;
    }
    status = dotr_practice_stage_frame_finish(&frame->stage, preceding, frame->spans);
    if(status < 0)
        return status == -EAGAIN ? status : refuse(frame, status);
    /* Actor coverage can sample PAL8 in an RTT before the main submit.
     * Publish once per scene, never over the outgoing palette user. */
    dotr_duel_window_assets_t *assets = &frame->hud.windows->assets;
    if(assets->practice && !assets->active) {
        if(preceding && pvr_render_ticket_wait(preceding, PVR_RENDER_STAGE_COMPLETE, 5000) < 0)
            return refuse(frame, errno ? -errno : -EIO);
        status = dotr_duel_windows_activate(assets, frame->hud.media.windows.generation);
        if(status < 0)
            return refuse(frame, status);
    }
    while(frame->next_actor_tint < frame->actors.count) {
        dotr_practice_tint_t *tint = &frame->actor_tint[frame->next_actor_tint];
        status = dotr_practice_tint_render(tint, preceding);
        if(status < 0)
            return status == -EAGAIN ? status : refuse(frame, status);
        dotr_field_packet_buffer_t field = frame->stage.spans[DOTR_WORLD_ORDERED_FIELD];
        field.bytes = frame->actor_offset;
        status = dotr_practice_tint_append(tint, &field);
        if(status < 0)
            return refuse(frame, status);
        if(field.bytes != frame->actor_offset + tint->bytes)
            return refuse(frame, -EIO);
        frame->actor_offset = field.bytes;
        ++frame->next_actor_tint;
    }
    status = dotr_practice_hud_frame_prepare(&frame->hud, preceding);
    if(status < 0)
        return status == -EAGAIN ? status : refuse(frame, status);
    status = dotr_practice_hud_frame_append(&frame->hud, &frame->ui);
    if(status == 0 && frame->after)
        status = frame->after(&frame->ui, &frame->join, frame->hud.media.materials);
    if(status < 0)
        return refuse(frame, status);
    frame->spans[DOTR_WORLD_ORDERED_UI] = (dotr_world_span_t){frame->ui.packets, frame->ui.bytes};
    frame->ready = true;
    return 0;
}

int dotr_practice_world_frame_submit(const dotr_practice_world_frame_t *frame,
                                      const dotr_fade_color_t *fades, size_t fade_count,
                                      pvr_render_ticket_t *ticket) {
    if(!frame || !frame->ready || frame->retiring || !ticket || fade_count > 2 || (fade_count && !fades))
        return -EINVAL;
    int status = dotr_practice_hud_frame_activate(&frame->hud);
    if(!status)
        status = dotr_duel_window_media_activate_effect_palette(frame->hud.windows, &frame->effect_palette);
    if(status < 0)
        return status;
    const uint8_t *fog = frame->stage.fog_rgba;
    pvr_fog_vertex_color(fog[0] / 255.0f, fog[1] / 255.0f, fog[2] / 255.0f);
    return dotr_native_world_submit_base(&frame->stage.base.packets, frame->spans,
                                         fades, fade_count, frame->blur_level, ticket);
}

int dotr_practice_world_frame_retire(dotr_practice_world_frame_t *frame, bool close) {
    if(!frame)
        return -EINVAL;
    frame->retiring = true;
    int status;
    if(frame->pending_cards) {
        status = dotr_practice_cards_discard(frame->pending_cards);
        if(status < 0)
            return status;
        frame->pending_cards = NULL;
    }
    status = dotr_practice_hud_frame_retire(&frame->hud, close);
    if(status < 0)
        return status;
    status = dotr_practice_stage_frame_retire(&frame->stage, close);
    if(status < 0)
        return status;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_TINTS; ++i) {
        status = dotr_practice_tint_retire(&frame->actor_tint[i], close);
        if(status < 0)
            return status;
    }
    status = dotr_practice_actor_frame_retire(&frame->actors);
    if(status < 0)
        return status;
    frame->next_actor_tint = 0;
    if(frame->cards.media) {
        status = dotr_practice_card_bank_retire(&frame->cards);
        if(status < 0)
            return status;
    }
    if(frame->generation) {
        status = dotr_practice_scene_release(frame->scene, frame->generation);
        if(status < 0)
            return status;
        frame->generation = 0;
    }
    frame->scene = NULL;
    frame->medium = 0;
    frame->failure = 0;
    frame->captured = frame->ready = frame->retiring = false;
    return 0;
}
