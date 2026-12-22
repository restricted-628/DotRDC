#include "campaign_map_world.h"
#include "campaign_map_fade.h"
#include "campaign_map_present.h"
#include "campaign_cloud.h"
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
#include "campaign_map_effects.h"
#endif
#include "card_frame.h"
#include <errno.h>

static dotr_battle_fields_t fields;
static struct {
    pvr_txr_surface_t vmu;
    _Alignas(32) pvr_poly_hdr_t vmu_header;
    uint32_t medium;
    unsigned bank;
    unsigned set, next;
    enum { IDLE, DRAIN, RETIRE, LOAD } transition;
    dotr_model_verify_t verify;
    int failure;
    bool requested, ready, closing;
} map;

const pvr_poly_hdr_t *dotr_campaign_map_vmu_header(void) {
    return map.ready && map.vmu.vram ? &map.vmu_header : NULL;
}

int dotr_campaign_map_arm(unsigned bank, uint32_t medium, dotr_model_verify_t verify) {
    if(bank >= 4 || !medium || !verify) return -EINVAL;
    if(map.medium) return -EBUSY;
    pvr_poly_cxt_t base;
    pvr_poly_cxt_col(&base, PVR_LIST_OP_POLY);
    base.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    base.gen.fog_type = PVR_FOG_VERTEX;
    base.gen.specular = true;
    base.txr.env = PVR_TXRENV_MODULATE;
    int rc = dotr_campaign_leader_begin(medium, verify, &base);
    if(rc) return rc;
    map.medium = medium;
    map.bank = bank;
    map.verify = verify;
    return 0;
}

int dotr_campaign_map_request(void) {
    if(!map.medium) return 0;
    /* Claim even a failed request. Never retry it as an ordinary merge. */
    if(map.requested || map.closing) map.failure = -EBUSY;
    map.requested = true;
    map.set = 2;
    if(!map.failure && !dotr_practice_actor_game_owns(30)) map.failure = -ENODATA;
    if(!map.failure) {
        int rc = dotr_map_fields_begin(&fields, map.bank, map.medium, map.verify);
        if(rc != -EAGAIN) map.failure = rc;
    }
    return 1;
}

int dotr_campaign_map_select(unsigned set) {
    if(set != 0 && set != 2) return -EINVAL;
    if(!map.medium || map.closing) return -ENODEV;
    if(map.failure) return map.failure;
    if(map.transition != IDLE) return -EBUSY;
    if(!map.requested) {
        /* Direct late-story entries use the ordinary phase-3 barrier.
         * Unlike the map they do not book a player or rival. */
        if(set != 0) return -EINVAL;
        map.set = set;
        map.requested = true;
        return 0;
    }
    if(!map.ready) return -EBUSY;
    if(map.set == set) return 0;
    if(set == 2 && !dotr_practice_actor_game_owns(30)) return -ENODATA;
    map.next = set;
    map.transition = DRAIN;
    return 0;
}

int dotr_campaign_map_step(void) {
    if(map.transition == IDLE) return 0;
    if(map.failure) return map.failure;
    int rc = 0;
    if(map.transition == DRAIN) {
        rc = dotr_map_present_drain(map.medium);
        if(!rc) map.transition = RETIRE;
    }
    if(!rc && map.transition == RETIRE) {
        /* Slots 30/31 and HUD survive. Only one event group can own
         * 34..73, and its sampled surfaces must retire before reuse. */
        rc = dotr_battle_fields_close(&fields);
        if(!rc) {
            map.ready = false;
            map.set = map.next;
            map.transition = LOAD;
        }
    }
    if(!rc) rc = dotr_campaign_map_poll();
    if(!rc) map.transition = IDLE;
    else if(rc != -EAGAIN) map.failure = rc;
    return rc;
}

int dotr_campaign_map_poll(void) {
    if(!map.medium) return 0;
    if(map.failure) return map.failure;
    if(map.closing || !map.requested) return -EBUSY;
    if(map.ready) return 0;
    int rc = 0;
    if(!fields.state)
        rc = dotr_campaign_fields_begin(&fields, map.set, map.bank, map.medium, map.verify);
    /* Keep one reader in flight. Publish the field only after the leader
     * has its real bounds, texture bindings and motion clocks. */
    if(!rc && map.set == 2) rc = dotr_practice_actor_game_poll(map.medium);
    if(!rc) rc = dotr_battle_fields_poll(&fields, map.medium);
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    if(!rc) rc = dotr_map_fx_poll();
#endif
    if(!rc && !map.vmu.vram) rc = dotr_vmu_sprite_load(&map.vmu, &map.vmu_header);
    if(!rc) rc = dotr_battle_fields_publish(&fields, map.medium);
    if(rc && rc != -EAGAIN) map.failure = rc;
    map.ready = !rc;
    return rc;
}

int dotr_campaign_map_close(void) {
    if(!map.medium) return 0;
    map.closing = true;
    int rc = dotr_battle_fields_close(&fields);
    if(!rc) rc = dotr_practice_actor_game_close();
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    if(!rc) rc = dotr_map_fx_close();
#endif
    if(!rc) {
        if(map.vmu.vram) pvr_txr_surface_release(&map.vmu);
        map = (typeof(map)){0};
    }
    return rc;
}

static int after_scene(dotr_campaign_map_frame_t *frame, const dotr_campaign_map_ui_t *ui) {
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    /* Actor capture has finalized these spans. Only ordered can still
     * grow (tint or crop); borrow the largest other tail for FX. Keep
     * the tail out of the crop and concatenate it at snapshot time. */
    const dotr_field_packet_buffer_t *spans[]={&frame->scene.opaque,&frame->sorted,&frame->scene.cutout};
    for(unsigned i=0;i<3;++i) {
        const dotr_field_packet_buffer_t *span=spans[i];
        if(span->bytes>span->capacity) return frame->failure=-ENOSPC;
        size_t free_bytes=span->capacity-span->bytes;
        if(!i || free_bytes>frame->effects.capacity)
            frame->effects=(dotr_field_packet_buffer_t){
                (uint8_t *)span->packets+span->bytes,free_bytes,0};
    }
    int status=dotr_map_fx_capture(&frame->effects,frame->scene.gs_origin_x,frame->scene.gs_origin_y);
    if(status) return frame->failure=status==-EAGAIN ? -EBUSY : status;
#endif
    /* Capture the authored cloud tick once, but append after any deferred
     * leader composite so a crop cannot absorb the full-screen curtain. */
    frame->has_cloud = dotr_campaign_map_cloud(&frame->cloud);
    int rc = dotr_campaign_map_after(ui);
    if(rc) return frame->failure = rc == -EAGAIN ? -EBUSY : rc;
    return 0;
}

int dotr_campaign_map_capture(dotr_campaign_map_frame_t *frame, uint32_t medium,
    dotr_practice_model_work_t *work, const dotr_field_packet_buffer_t coverage[2],
    void *color, size_t capacity, const dotr_campaign_map_ui_t *ui) {
    if(!frame || !work || !coverage || !ui) return -EINVAL;
    if(frame->lease || frame->failure || frame->leader.captured) return -EBUSY;
    if(map.failure) return map.failure;
    if(!map.ready || map.transition != IDLE || map.closing || medium != map.medium) return -ESTALE;
    /* A pending opponent never stalls the map. Continue to replace old
     * display banks so the previous opponent's leases can actually drain. */
    int service = dotr_practice_actor_game_service(medium);
    if(service && service != -EAGAIN) return map.failure = service;
    dotr_practice_actor_slot_t *actors[DOTR_PRACTICE_ACTOR_COUNT] = {
        dotr_practice_actor_game_draw_slot(30)
    };
    if(map.set == 2 && !actors[0]) return -ENODATA;
    dotr_scene_models_t models;
    int rc = dotr_map_fields_acquire(&fields, medium, &frame->lease, &models);
    if(rc) return rc;
    models.work = work;
    if(map.set == 0) {
        rc = dotr_scene_capture_late_stones(&frame->scene, &models);
        if(rc) return frame->failure = rc;
        frame->stones = true;
        return after_scene(frame, ui);
    }
    dotr_practice_draw_view_t view;
    rc = dotr_scene_capture_map_view(&frame->scene, &models, &view);
    if(rc) return frame->failure = rc;
    /* The last map command updates slot 30. Only the following unit pass
     * consumes its position and advances its texture clock. */
    frame->leader.ordered = frame->scene.ordered;
    /* The actor may rebalance adjacent packet spans. Preserve lengths,
     * not pointers to the old split. */
    const size_t prefix[] = {frame->scene.opaque.bytes, frame->scene.cutout.bytes,
                             frame->scene.ordered.bytes, frame->sorted.bytes};
    frame->leader.map_leader = true;
    rc = dotr_practice_actor_frame_capture(&frame->leader, actors, medium, &view, work,
        frame->scene.fog_rgba, &frame->scene.opaque, &frame->scene.cutout, &frame->sorted, coverage);
    if(rc) return frame->failure = rc;
    frame->scene.ordered = frame->leader.ordered;
    if(frame->leader.mixed_fade) {
        rc = dotr_campaign_crop_prepare(frame, prefix);
        if(rc) return frame->failure = rc;
    } else if(frame->leader.count) {
        rc = dotr_campaign_tint_prepare_leader(&frame->fade, frame->leader.layer, color, capacity);
        if(rc < 0) return frame->failure = rc;
    }
    return after_scene(frame, ui);
}

int dotr_campaign_map_activate(const dotr_campaign_map_frame_t *frame) {
    if(!frame || !frame->lease) return -EINVAL;
    if(frame->failure) return frame->failure;
    if(!frame->complete) return -EAGAIN;
    return dotr_battle_fields_activate(&fields, frame->lease);
}

int dotr_campaign_map_finish(dotr_campaign_map_frame_t *frame, const pvr_render_ticket_t *previous) {
    if(!frame || !frame->lease) return -EINVAL;
    if(frame->failure) return frame->failure;
    if(frame->complete) return 0;
    int rc = 0;
    if(frame->leader.mixed_fade) {
        rc = dotr_campaign_crop_finish(frame, &fields, previous);
    } else if(!frame->stones) {
        rc = dotr_practice_tint_render(&frame->fade, previous);
        if(!rc) rc = dotr_practice_tint_append(&frame->fade, &frame->scene.ordered);
    }
    if(rc == -EAGAIN) return rc;
    if(!rc && frame->has_cloud)
        rc = dotr_campaign_cloud_append(&frame->cloud,
            frame->effects.bytes ? &frame->effects : &frame->scene.ordered);
    if(rc) return frame->failure = rc;
    frame->complete = true;
    return 0;
}

int dotr_campaign_map_retire(dotr_campaign_map_frame_t *frame) {
    if(!frame) return -EINVAL;
    int rc = frame->leader.mixed_fade ? dotr_campaign_crop_retire(frame) :
                                      dotr_practice_tint_retire(&frame->fade, true);
    if(!rc) rc = dotr_practice_actor_frame_retire(&frame->leader);
    if(!rc && frame->lease) rc = dotr_battle_fields_release(&fields, frame->lease);
    if(!rc) *frame = (dotr_campaign_map_frame_t){0};
    return rc;
}
