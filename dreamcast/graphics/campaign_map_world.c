#include "campaign_map_world.h"
#include "campaign_map_fade.h"
#include "card_frame.h"
#include <errno.h>

static dotr_battle_fields_t fields;
static struct {
    pvr_txr_surface_t vmu;
    _Alignas(32) pvr_poly_hdr_t vmu_header;
    uint32_t medium;
    unsigned bank;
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
    if(!map.failure && !dotr_practice_actor_game_owns(30)) map.failure = -ENODATA;
    if(!map.failure) {
        int rc = dotr_map_fields_begin(&fields, map.bank, map.medium, map.verify);
        if(rc != -EAGAIN) map.failure = rc;
    }
    return 1;
}

int dotr_campaign_map_poll(void) {
    if(!map.medium) return 0;
    if(map.failure) return map.failure;
    if(map.closing || !map.requested) return -EBUSY;
    if(map.ready) return 0;
    int rc = 0;
    if(!fields.state)
        rc = dotr_map_fields_begin(&fields, map.bank, map.medium, map.verify);
    /* Keep one reader in flight. Publish the field only after the leader
     * has its real bounds, texture bindings and motion clocks. */
    if(!rc) rc = dotr_practice_actor_game_poll(map.medium);
    if(!rc) rc = dotr_battle_fields_poll(&fields, map.medium);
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
    if(!rc) {
        if(map.vmu.vram) pvr_txr_surface_release(&map.vmu);
        map = (typeof(map)){0};
    }
    return rc;
}

int dotr_campaign_map_capture(dotr_campaign_map_frame_t *frame, uint32_t medium,
    dotr_practice_model_work_t *work, const dotr_field_packet_buffer_t coverage[2],
    void *color, size_t capacity, const dotr_campaign_map_ui_t *ui) {
    if(!frame || !work || !coverage || !ui) return -EINVAL;
    if(frame->lease || frame->failure || frame->leader.captured) return -EBUSY;
    if(map.failure) return map.failure;
    if(!map.ready || map.closing || medium != map.medium) return -ESTALE;
    /* A pending opponent never stalls the map. Continue to replace old
     * display banks so the previous opponent's leases can actually drain. */
    int service = dotr_practice_actor_game_service(medium);
    if(service && service != -EAGAIN) return map.failure = service;
    dotr_practice_actor_slot_t *actors[DOTR_PRACTICE_ACTOR_COUNT] = {
        dotr_practice_actor_game_draw_slot(30)
    };
    if(!actors[0]) return -ENODATA;
    dotr_scene_models_t models;
    int rc = dotr_map_fields_acquire(&fields, medium, &frame->lease, &models);
    if(rc) return rc;
    models.work = work;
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
    rc = dotr_campaign_map_after(ui);
    /* A partly advanced game frame cannot be retried as media I/O. */
    if(rc) return frame->failure = rc == -EAGAIN ? -EBUSY : rc;
    return 0;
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
    int rc;
    if(frame->leader.mixed_fade) {
        rc = dotr_campaign_crop_finish(frame, &fields, previous);
    } else {
        rc = dotr_practice_tint_render(&frame->fade, previous);
        if(!rc) rc = dotr_practice_tint_append(&frame->fade, &frame->scene.ordered);
    }
    if(rc == -EAGAIN) return rc;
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
