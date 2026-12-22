#include "battle_room.h"
#include "practice_actor_game.h"
#include <errno.h>

int dotr_battle_room_enter(dotr_battle_room_t *room, const dotr_native_world_renderer_t *renderer,
        unsigned stage, unsigned first_bank, unsigned banks, uint32_t medium, dotr_model_verify_t verify) {
    if(!room || !renderer || !verify || !medium) return -EINVAL;
    if(room->leaving) return -EBUSY;
    if(!room->fields.state) {
        int rc = dotr_battle_fields_begin(&room->fields, stage, first_bank, banks, medium, verify);
        if(rc) return rc;
        room->renderer = renderer;
        room->stage = stage;
        room->first_bank = first_bank;
        room->banks = banks;
        room->medium = medium;
    }
    if(renderer != room->renderer || stage != room->stage || medium != room->medium ||
       first_bank != room->first_bank || banks != room->banks) return -ESTALE;
    if(room->active) return 0;

    /* Keep the board available while I/O runs. Release its replay frames
     * only once the new meshes are ready, before publishing game slots. */
    int rc = dotr_battle_fields_poll(&room->fields, medium);
    if(!rc) rc = dotr_native_world_drain(renderer);
    if(!rc) rc = dotr_battle_fields_publish(&room->fields, medium);
    if(!rc) room->active = true;
    return rc;
}

int dotr_battle_room_leave(dotr_battle_room_t *room) {
    if(!room) return -EINVAL;
    if(!room->fields.state) return 0;
    room->leaving = true;
    if(room->active) {
        int rc = dotr_native_world_drain(room->renderer);
        if(rc) return rc;
        room->active = false;
    }
    /* A partial load has no display banks, but may still own a transfer.
     * Preserve fields.serial across battles so stale leases cannot alias. */
    int rc = dotr_battle_fields_close(&room->fields);
    if(!rc) {
        room->renderer = NULL;
        room->medium = 0;
        room->leaving = false;
    }
    return rc;
}

int dotr_battle_frame_release(dotr_battle_frame_t *frame) {
    if(!frame || !frame->fields || !frame->lease) return -EINVAL;
    for(int i=1; i>=0; --i) {
        if(!frame->actor_leases[i]) continue;
        int rc = dotr_practice_actor_slot_release(frame->owners[i], frame->actor_leases[i]);
        if(rc) return rc;
        frame->actor_leases[i] = 0;
        frame->views[i] = NULL;
        frame->actors[i] = NULL;
        frame->owners[i] = NULL;
    }
    int rc = dotr_battle_fields_release(frame->fields, frame->lease);
    if(!rc) *frame = (dotr_battle_frame_t){0};
    return rc;
}

/* Field activation replaces whole 256-entry banks. Check the actual used
 * prefix, not the size of the reservation. A PAL4 bank aliases 1/16 of it. */
static int check_colors(const pvr_chunk_texture_table_view_t *textures,
                        unsigned first, unsigned count) {
    const pvr_chunk_texture_table_t *table = &textures->table;
    for(size_t i=0; i<table->binding_count; ++i) {
        const pvr_chunk_texture_binding_t *binding = &table->bindings[i];
        unsigned bank = binding->palette;
        if(binding->surface->format == PVR_TXR_SURFACE_PAL4BPP) bank /= 16;
        else if(binding->surface->format != PVR_TXR_SURFACE_PAL8BPP) continue;
        if(bank >= first && bank - first < count) return -ENOSPC;
    }
    return 0;
}

int dotr_battle_frame_acquire(dotr_battle_room_t *room, uint32_t medium, dotr_battle_frame_t *frame) {
    if(!room || !frame) return -EINVAL;
    if(frame->lease) return -EBUSY;
    if(!room->active || room->leaving || medium != room->medium) return -ESTALE;
    const int colors = dotr_battle_field_palettes(room->stage);
    if(colors < 0) return colors;
    int slots[2];
    int rc = dotr_battle_actor_slots(slots);
    if(rc) return rc;
    dotr_battle_field_view_t view;
    rc = dotr_battle_fields_acquire(&room->fields, medium, &view);
    if(rc) return rc;
    *frame = (dotr_battle_frame_t){.fields=&room->fields, .lease=view.lease};
    if(view.stage != room->stage) rc = -ESTALE;
    for(unsigned i=0; !rc && i<2; ++i) {
        if(slots[i] < 0) continue;
        dotr_practice_actor_slot_t *owner = dotr_practice_actor_game_draw_slot(slots[i]);
        if(!owner) {
            rc = dotr_practice_actor_game_status(slots[i]);
            if(!rc) rc = -ESTALE;
            break;
        }
        const dotr_practice_actor_view_t *asset;
        frame->owners[i] = owner;
        rc = dotr_practice_actor_slot_acquire(owner, medium, &asset, &frame->actor_leases[i]);
        if(rc) break;
        const dotr_practice_actor_mesh_t *mesh =
            dotr_practice_actor_slot_mesh(owner, frame->actor_leases[i]);
        const dotr_practice_model_draw_t *draw = dotr_practice_actor_mesh_draw(mesh);
        if(!draw || !draw->asset || !asset || asset->slot != (unsigned)slots[i] ||
           draw->asset->slot != asset->slot) rc = -ESTALE;
        if(!rc) rc = check_colors(&asset->textures, room->first_bank, colors);
        if(!rc) rc = check_colors(&asset->animated_textures, room->first_bank, colors);
        if(!rc) {
            frame->actors[i] = draw;
            frame->views[i] = asset;
        }
    }
    if(!rc) return 0;
    int released = dotr_battle_frame_release(frame);
    return released ? released : rc;
}
