#include "practice_world_frame.h"
#include "effect_packet_move.h"
#include "practice_actor_game.h"
#ifdef DOTR_BOARD_SHADOWS
#include "board_contacts.h"
#endif
#ifdef DOTR_DREAMCAST_BATTLE_POOL
#include "dreamcast/campaign_effect_draw.h"
#endif
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
#include "battle_world.h"
#include <stdlib.h>
#endif

#include <errno.h>
#include <stdio.h>
#include <string.h>

#ifdef DOTR_BATTLE_FLARE_OWNER
#include "battle_flare_pvr.h"
#include "practice_world_flare.inc"
#endif

extern int8_t SzGame_InqAutoBlur(void);

static int refuse_at(dotr_practice_world_frame_t *frame, int status, unsigned line) {
    fprintf(stderr, "DotR: duel capture line %u status %d, actors %u, opaque %lu, field %lu, UI %lu\n",
            line, status, (unsigned)frame->actors.count,
            (unsigned long)frame->stage.spans[DOTR_WORLD_OPAQUE].bytes,
            (unsigned long)frame->stage.spans[DOTR_WORLD_ORDERED_FIELD].bytes,
            (unsigned long)frame->ui.bytes);
    frame->failure = status == -EAGAIN ? -EBUSY : status < 0 ? status : -EIO;
    return frame->failure;
}
#define refuse(frame, status) refuse_at(frame, status, __LINE__)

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
    dotr_field_packet_buffer_t *sorted = &spans[DOTR_WORLD_SORTED_WORLD];
    /* Once actors finish, compact the adjacent sorted list once. Keep its
     * unused reservation for later effects that still append to this list. */
    if(opaque->bytes < opaque->capacity && sorted->capacity &&
       opaque_base + opaque->capacity == sorted->packets &&
       (uint8_t *)sorted->packets + sorted->capacity == field->packets &&
       sorted->bytes <= sorted->capacity && field->bytes <= field->capacity) {
        const size_t unused = opaque->capacity - opaque->bytes;
        if(field->capacity > SIZE_MAX - unused)
            return;
        uint8_t *next = opaque_base + opaque->bytes;
        dotr_packet_move(next, sorted->packets, sorted->bytes);
        sorted->packets = next;
        next += sorted->capacity;
        dotr_packet_move(next, field->packets, field->bytes);
        field->packets = next;
        field->capacity += unused;
        opaque->capacity = opaque->bytes;
        return;
    }
    if(opaque->bytes >= opaque->capacity || field->bytes > field->capacity)
        return;
    const size_t unused = opaque->capacity - opaque->bytes;
    if(opaque_base + opaque->capacity != field->packets ||
       field->capacity > SIZE_MAX - unused)
        return;
    /* Actor capture is the last opaque writer. Move only the existing
     * field prefix before reserving any actor silhouettes. Stage offsets
     * are relative to this span; the combined TA budget does not change. */
    dotr_packet_move(opaque_base + opaque->bytes, field->packets, field->bytes);
    field->packets = opaque_base + opaque->bytes;
    field->capacity += unused;
    opaque->capacity = opaque->bytes;
}

/* The terrain tint no longer owns any scratch. The HUD preview still
 * owns its range whenever visible. */
static void actor_ranges(const dotr_practice_world_frame_t *frame,
                         const dotr_practice_frame_buffers_t *buffers,
                         dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS]) {
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_TINTS; ++i)
        coverage[i] = (dotr_field_packet_buffer_t){
            buffers->actor_coverage[i].packets, buffers->actor_coverage[i].capacity, 0,
        };
    const dotr_practice_frame_buffer_t *preview = &buffers->preview_cutout;
    if(!frame->hud.visible &&
       (uint8_t *)preview->packets + preview->capacity == coverage[0].packets) {
        coverage[0].packets = preview->packets;
        coverage[0].capacity += preview->capacity;
    }
    if((uint8_t *)coverage[1].packets + coverage[1].capacity == buffers->tint.packets)
        coverage[1].capacity += buffers->tint.capacity;
}

static int reserve_actor_tints(dotr_practice_world_frame_t *frame) {
    dotr_field_packet_buffer_t *field = &frame->stage.spans[DOTR_WORLD_ORDERED_FIELD];
    frame->actor_offset = field->bytes;
    if(!frame->actors.count)
        return 0;
    /* Fix the ordered split before lending each unfilled composite slot
     * to its own color pass. The ticket must complete before append
     * overwrites that slot. Later cards and effects start after all slots. */
    borrow_ordered_packets(frame->stage.spans);
    if(field->bytes > field->capacity)
        return -ENOSPC;
    const size_t left = field->capacity - field->bytes;
    size_t total = 0;
    for(unsigned i = 0; i < frame->actors.count; ++i) {
        dotr_practice_tint_t *tint = &frame->actor_tint[i];
        uint8_t *color = (uint8_t *)field->packets + field->bytes + total;
        int status = dotr_practice_tint_prepare_actor(tint, &frame->actors.layer[i],
                                                      color, left - total);
        if(status < 0)
            return status;
        if(tint->bytes > left - total)
            return -ENOSPC;
        total += tint->bytes;
    }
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

    dotr_practice_scene_frame_t scene;
    int status = dotr_practice_scene_acquire(sources->scene, sources->medium, &scene);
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

#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    if(frame->battle) {
        if(!frame->battle->ready) return refuse(frame, -ESTALE);
        const dotr_scene_model_frame_t *field = &frame->battle->display;
        memcpy(frame->stage.spans, spans, sizeof spans);
        frame->stage.spans[DOTR_WORLD_OPAQUE] = field->opaque;
        frame->stage.spans[DOTR_WORLD_CUTOUT] = field->cutout;
        frame->stage.spans[DOTR_WORLD_SORTED_WORLD] = frame->battle->sorted;
        frame->stage.spans[DOTR_WORLD_ORDERED_FIELD] = field->ordered;
        memcpy(frame->stage.fog_rgba, field->has_fog ? field->fog_rgba : view.view.base_fog_rgba,
               sizeof frame->stage.fog_rgba);
        frame->stage.generation = scene.generation;
        frame->stage.ready = frame->stage.after_stage = true;
        frame->actors.battle = &frame->battle->held;
    } else
#endif
    {
        status = dotr_practice_stage_frame_capture_base(&frame->stage, &scene, &view, sources->model_scratch,
                           spans);
        if(status < 0)
            return refuse(frame, status);
    }

    status = dotr_practice_hud_frame_capture(&frame->hud, sources->windows, sources->medium,
                       &scene, sources->model_scratch, buffers->preview_opaque.packets,
                       buffers->preview_opaque.capacity, buffers->preview_cutout.packets,
                       buffers->preview_cutout.capacity);
    if(status < 0)
        return refuse(frame, status);

    if(!frame->battle)
        status = dotr_practice_stage_frame_capture_after(&frame->stage, &scene, &view, sources->model_scratch);
    if(status < 0)
        return refuse(frame, status);
    dotr_practice_actor_slot_t *actors[DOTR_PRACTICE_ACTOR_COUNT] = {0};
    if(!frame->battle) {
        for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i)
            actors[i] = dotr_practice_actor_game_draw_slot(dotr_practice_actor_slots[i]);
    }
    dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS];
    actor_ranges(frame, buffers, coverage);
    frame->actors.ordered = frame->stage.spans[DOTR_WORLD_ORDERED_FIELD];
    status = dotr_practice_actor_frame_capture(&frame->actors, actors, sources->medium, &view,
        sources->model_scratch, frame->stage.fog_rgba, &frame->stage.spans[DOTR_WORLD_OPAQUE],
        &frame->stage.spans[DOTR_WORLD_CUTOUT], &frame->stage.spans[DOTR_WORLD_SORTED_WORLD], coverage);
    if(status < 0)
        return refuse(frame, status);

    frame->stage.spans[DOTR_WORLD_ORDERED_FIELD] = frame->actors.ordered;
    status = reserve_actor_tints(frame);
    if(status < 0)
        return refuse(frame, status);
    dotr_field_packet_buffer_t *field = &frame->stage.spans[DOTR_WORLD_ORDERED_FIELD];

#if defined(DOTR_DREAMCAST_PRACTICE_C612) || defined(DOTR_DREAMCAST_PRACTICE_C500) || defined(DOTR_DREAMCAST_BATTLE_POOL)
    int large;
#ifdef DOTR_DREAMCAST_BATTLE_POOL
    const unsigned recipe = dotr_battle_packet_needs(&large);
    (void)recipe;
#else
    large = SzEffect_IsUse2(0, 612) | SzEffect_IsUse2(0, 500);
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    large |= SzEffect_IsUse2(0, 523);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    large |= SzEffect_IsUse2(0, 509) | SzEffect_IsUse2(0, 547);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    large |= SzEffect_IsUse2(0, 518) | SzEffect_IsUse2(0, 533);
#endif
#endif
    if(large & 1)
        borrow_ordered_packets(frame->stage.spans);
#endif
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i)
        spans[i] = frame->stage.spans[i];
    dotr_duel_effect_cards_t *anchors = &sources->card_scratch->anchors;
    *anchors = (dotr_duel_effect_cards_t){0};
    frame->effect_palette = (dotr_duel_effect_palette_t){0};
    dotr_field_history_t *history = &frame->stage.base.packets.history;
    *history = (dotr_field_history_t){0};
#ifdef DOTR_BATTLE_FLARE_OWNER
    world_flare_t flare;
    flare.mesh=dotr_b_model_recipe(recipe);
    bool shot=flare.mesh || dotr_b_flare_recipe(recipe);
    if(shot) {
        status=world_flare_begin(&flare,frame,buffers,sources->model_scratch);
        if(status) return refuse(frame,status);
        /* The radial attack repeats one actor image ten times. Bound
         * only that intermediate, keeping both full-size fighter draws. */
        flare.source.compact = recipe == DOTR_POOL_RECIPE(0);
        if(flare.mesh && (status=dotr_battle_shot_bind(world_mesh_capture,&flare))) {
            dotr_flare_finish(&flare.capture,status);
            return refuse(frame,status);
        }
    }
    if(frame->battle) {
        status=dotr_battle_feedback_bind(&frame->feedback);
        if(status) {
            if(flare.mesh) dotr_battle_shot_bind(NULL,NULL);
            if(shot) dotr_flare_finish(&flare.capture,status);
            return refuse(frame,status);
        }
    }
#endif
    status = sources->effects(sources->effect_context, &scene, &view, sources->model_scratch,
                             frame->stage.spans, frame->stage.fog_rgba, anchors,
                             &frame->effect_palette, history, &frame->hud.media);
#ifdef DOTR_BATTLE_FLARE_OWNER
    sources->model_scratch->shot.model = NULL;
    if(flare.mesh) dotr_battle_shot_bind(NULL,NULL);
    if(frame->battle) dotr_battle_feedback_bind(NULL);
    if(shot) {
        /* Earlier key-zero fades replay after the captured fan. */
        int rc=dotr_flare_finish(&flare.capture,status);
        if(!status) status=rc;
        if(!status && !flare.mesh) status=dotr_practice_flare_record(&flare.capture,&frame->shot,field);
        if(!status && flare.tail.bytes) {
            if(flare.tail.bytes>field->capacity-field->bytes) status=-ENOSPC;
            else {
                memcpy((uint8_t *)field->packets+field->bytes,flare.fades,flare.tail.bytes);
                field->bytes+=flare.tail.bytes;
            }
        }
    }
#endif
    if(status != 0)
        return refuse(frame, status);
    for(unsigned i = 0; i < DOTR_PRACTICE_STAGE_SPANS; ++i) {
        const dotr_field_packet_buffer_t *span = &frame->stage.spans[i];
        if(span->packets != spans[i].packets || span->capacity != spans[i].capacity ||
           span->bytes < spans[i].bytes || span->bytes > span->capacity || (span->bytes & 31u))
            return refuse(frame, -EINVAL);
    }

#ifdef DOTR_BOARD_SHADOWS
    /* Borrow only unused opaque storage after all emitters and any packet
     * rebalancing. The normal frame snapshot then retains the suffix. */
    size_t *modifiers=&frame->stage.base.packets.modifier_bytes;
    *modifiers=0;
    if(frame->actors.contact_count) {
        const dotr_model_view_t *v=&view.view;
        matrix_t camera;
        memcpy(camera,v->world_to_view,sizeof(camera));
        pvr_frustum_t frustum;
        if(dotr_practice_projection(&frustum,&camera,v->view_to_screen[0][0],v->view_to_screen[1][1],
            v->view_to_screen[2][0],v->view_to_screen[2][1]+16,0,16,v->width,v->height+16,
            v->near_depth,v->far_depth)<0)
            return refuse(frame,-errno);
        pvr_mod_hdr_t header={0};
        pvr_mod_compile(&header,PVR_LIST_OP_MOD,PVR_MODIFIER_INCLUDE_LAST_POLY,PVR_CULLING_NONE);
        dotr_field_packet_buffer_t *op=&frame->stage.spans[DOTR_WORLD_OPAQUE];
        status=dotr_board_contacts((uint8_t *)op->packets+op->bytes,op->capacity-op->bytes,
            modifiers,&frustum,frame->actors.contacts,frame->actors.contact_count,&header);
        if(status<0 && status!=-ENOSPC) return refuse(frame,status);
        op->bytes+=*modifiers;
    }
#endif
    if(anchors->count && anchors->offset < spans[DOTR_WORLD_ORDERED_FIELD].bytes)
        return refuse(frame, -EINVAL);
    status = dotr_practice_cards_capture(sources->card_scratch, &frame->cards, sources->cards,
                                        frame->hud.media.bases, &view.view, sources->medium,
                                        sources->back_generation, field->packets, field->capacity, field->bytes);
    if(status < 0)
        return refuse(frame, status);
    frame->pending_cards = sources->card_scratch;
    if(!frame->battle)
        frame->pending_cards->cutout = &frame->stage.spans[DOTR_WORLD_CUTOUT];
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
        status=dotr_first_practice_after(&frame->dialog.capture);
        if(status) return refuse(frame,status);
        frame->dialog.scratch=frame->pending_cards;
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
    dotr_practice_dialog_bank_t *dialog=&frame->dialog;
    const dotr_native_picture_t *picture=&dialog->capture.modal.picture;
    if(!picture->extent) picture=&dialog->capture.detail.picture;
    else if(dialog->capture.detail.picture.extent) return refuse(frame,-EBADMSG);
    if(frame->after && picture->extent && !(dialog->art.ready&1) &&
       picture->top<448 && picture->top+picture->extent>0) {
        if(!dialog->open) {
            if(dotr_picture_open_count(&dialog->picture,1)<0)
                return refuse(frame,errno ? -errno : -EIO);
            dialog->open=true;
        }
        status=dotr_picture_read(&dialog->picture,picture->row,&dialog->art.pins[0]);
        if(status) return status==-EAGAIN ? status : refuse(frame,status);
        dialog->art.frame=&dialog->picture;
        dialog->art.ready=1;
    }
    status = dotr_practice_stage_frame_finish(&frame->stage, frame->spans);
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
#ifdef DOTR_BATTLE_FLARE_OWNER
    status=dotr_battle_feedback_prepare(&frame->feedback,preceding);
    if(status<0) return status==-EAGAIN ? status : refuse(frame,status);
    for(unsigned i=0;i<DOTR_WORLD_SHOTS;++i) {
        dotr_practice_model_shot_t *shot=world_shot_at(frame,i);
        if(!shot->key.serial || !shot->image.bytes) continue;
        status=dotr_practice_tint_render(&shot->image,preceding);
        if(!status && frame->matte[i].bytes)
            status=dotr_practice_tint_render(&frame->matte[i],preceding);
        if(status<0) return status==-EAGAIN ? status : refuse(frame,status);
    }
#endif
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
    if(!frame->hud.layers_recorded) {
        /* The opening HUD plus tutorial can exceed 32 KiB even without
         * card detail. Choose storage once, before any layer advances. */
        dotr_practice_stage_lend_ui(&frame->stage, &frame->ui, frame->join.capacity);
        status = dotr_practice_hud_frame_append(&frame->hud, &frame->ui);
        if(status < 0)
            return refuse(frame, status);
        const size_t after_at = frame->ui.bytes;
        if(frame->after)
            status = frame->after(dialog,&frame->ui, &frame->join, frame->hud.media.materials);
        dialog->scratch=NULL;
        if(status < 0)
            return refuse(frame, status);
        frame->hud.layers_recorded = true;
        if(frame->after && dotr_practice_trim_reveal(frame, after_at)) {
            /* The terrain preview is below the cover. No RTT needed. */
            frame->reveal_only = frame->hud.ready = frame->ready = true;
            return 0;
        }
    }
    const size_t layers = frame->ui.bytes;
    status = dotr_practice_hud_frame_prepare(&frame->hud, preceding, frame->stage.fog_rgba, &frame->ui);
    /* The panel only waits for its preview render. Keep loading-time
     * audio service if an actor is still streaming behind that panel. */
    if(status == -EAGAIN)
        return dotr_practice_actor_game_busy() ? -EAGAIN : -EINPROGRESS;
    if(status < 0)
        return refuse(frame, status);
    /* Budget the preview last, but draw it before banners and dialogue. */
    dotr_world_base_t *base = &frame->stage.base.packets;
    base->ui_insert_bytes = 0;
    if(frame->ui.bytes > layers && frame->hud.preview_at < layers) {
        base->ui_insert_at = frame->hud.preview_at;
        base->ui_insert_bytes = frame->ui.bytes - layers;
    }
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
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    if(!status && frame->battle)
        status = dotr_battle_world_activate(frame->battle, &frame->hud);
#endif
    if(status < 0)
        return status;
    const uint8_t *fog = frame->stage.fog_rgba;
    pvr_fog_vertex_color(fog[0] / 255.0f, fog[1] / 255.0f, fog[2] / 255.0f);
#ifdef DOTR_BATTLE_FLARE_OWNER
    if(frame->feedback.image.vram) pvr_txr_set_stride(640);
#endif
    status = dotr_native_world_submit_base(frame->reveal_only ? NULL : &frame->stage.base.packets, frame->spans,
                                          fades, fade_count, frame->blur_level, ticket);
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    if(frame->battle)
        return dotr_battle_world_submitted(frame->battle, status, ticket);
#endif
    return status;
}

#ifdef DOTR_DREAMCAST_BATTLE_WORLD
static int retire_battle_inputs(dotr_practice_world_frame_t *frame) {
    /* An aborted prepare has no display reader yet, but the highlight
     * producer may still sample a borrowed combatant. Keep its texture
     * and palette live until that ticket retires. Published frames
     * already finished every producer; check their display reader first. */
    if(!frame->ready) {
#ifdef DOTR_BATTLE_FLARE_OWNER
        int rc=world_shots_retire(frame,false);
        if(rc) return rc;
#endif
        for(unsigned i = 0; i < frame->actors.count; ++i) {
            int status = dotr_practice_tint_retire(&frame->actor_tint[i], false);
            if(status < 0)
                return status;
        }
    }
    return dotr_battle_world_retire(frame->battle);
}
#endif

int dotr_practice_world_frame_retire(dotr_practice_world_frame_t *frame, bool close) {
    if(!frame)
        return -EINVAL;
    frame->retiring = true;
    int status;
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    if(frame->battle) {
        status = retire_battle_inputs(frame);
        if(status) return status;
        frame->actors.battle = NULL;
        free(frame->battle);
        frame->battle = NULL;
    }
#endif
    if(frame->pending_cards) {
        status = dotr_practice_cards_discard(frame->pending_cards);
        if(status < 0)
            return status;
        frame->pending_cards = NULL;
    }
    if(frame->dialog.open) {
        dotr_picture_frame_t *picture=&frame->dialog.picture;
        status=dotr_picture_cancel(picture);
        if(status) return status;
        if(dotr_picture_discard(picture)<0 || dotr_picture_close(picture)<0)
            return errno ? -errno : -EIO;
        frame->dialog.open=false;
        frame->dialog.art=(dotr_deck_art_t){0};
    }
    frame->dialog.scratch=NULL;
#ifdef DOTR_BATTLE_FLARE_OWNER
    status=dotr_battle_feedback_retire(&frame->feedback);
    if(status) return status;
    status=world_shots_retire(frame,close);
    if(status) return status;
#endif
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
    frame->captured = frame->ready = frame->retiring = frame->reveal_only = false;
    return 0;
}
