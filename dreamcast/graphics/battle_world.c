#include "battle_world.h"
#include "practice_actor_mesh.h"
#include "dreamcast/fp32.h"
#include <errno.h>
#include <string.h>

extern int SzModel_GetPauseFlag(int);

static int complete(const pvr_render_ticket_t *ticket) {
    if(!ticket || !ticket->id) return 0;
    pvr_render_stage_t stage;
    if(pvr_render_ticket_get_stage(ticket, &stage) < 0)
        return errno ? -errno : -EIO;
    return stage >= PVR_RENDER_STAGE_COMPLETE ? 0 : -EAGAIN;
}

static dotr_field_packet_buffer_t empty(dotr_practice_frame_buffer_t range) {
    return (dotr_field_packet_buffer_t){range.packets, range.capacity, 0};
}

/* HUD previews are recorded after the offscreen producer completes. In
 * the stock single allocation the two preview ranges immediately precede
 * the three masks. Reuse them only during that interval. */
static void extend_masks(dotr_scene_model_frame_t *s,
                         const dotr_practice_frame_buffers_t *buffers) {
    const dotr_practice_frame_buffer_t a = buffers->preview_opaque, b = buffers->preview_cutout;
    if(!a.packets || !b.packets || (uint8_t *)a.packets + a.capacity != b.packets ||
       (uint8_t *)b.packets + b.capacity != s->opaque.packets) return;
    s->opaque.packets = a.packets;
    s->opaque.capacity += a.capacity + b.capacity;
}

/* Bind-time costs for one copy of each loaded model. These steer the
 * split, not admission: the stage can repeat or cull placements. */
typedef struct {
    size_t punch, ordered, mirror_punch, mirror_opaque, mirror_ordered;
} field_lists_t;

static int field_lists(const dotr_battle_frame_t *held, field_lists_t *lists) {
    dotr_scene_models_t scene = {0};
    int rc = dotr_battle_fields_scene(held->fields, held->lease, &scene);
    if(rc) return rc;
    for(unsigned i = 7; i <= 19; ++i) {
        const dotr_practice_model_draw_t *draw = scene.slots[i];
        if(!draw) continue;
        lists->punch += 32u * draw->cutout_packets;
        lists->ordered += 32u * draw->blend_packets;
        if(i == 7 || i == 16) {
            lists->mirror_punch += 32u * draw->cutout_packets;
            lists->mirror_opaque += 32u * draw->opaque_packets;
            lists->mirror_ordered += 32u * draw->blend_packets;
        }
    }
    return 0;
}

/* Keep [opaque][sorted][ordered][cutout] adjacent for the actor writer.
 * The ring alone exceeds the original board punch-through allocation. */
static void display_lists(dotr_battle_world_t *bank, const dotr_practice_frame_buffers_t *buffers,
                          const field_lists_t *field) {
    dotr_scene_model_frame_t *d = &bank->display;
    dotr_field_packet_buffer_t *tr = &bank->sorted;
    *tr = empty(buffers->lists[DOTR_WORLD_SORTED_WORLD]);
    uint8_t *base = d->opaque.packets;
    if(!base || !tr->packets || base + d->opaque.capacity != tr->packets ||
       (uint8_t *)tr->packets + tr->capacity != d->ordered.packets ||
       (uint8_t *)d->ordered.packets + d->ordered.capacity != d->cutout.packets) return;
    size_t punch = field->punch, ordered = field->ordered, blend = 0;
    for(unsigned i=0; i<2; ++i) {
        const dotr_practice_model_draw_t *draw = bank->held.actors[i];
        if(!draw) continue;
        punch += 32u * draw->cutout_packets;
        blend += 32u * draw->blend_packets;
    }
    /* Frustum clipping can split the checkerboard ring strips. Borrow
     * packet space from opaque without growing the frame allocation. */
    punch += 12 * 1024;
    if(punch < d->cutout.capacity) punch = d->cutout.capacity;
    if(ordered < d->ordered.capacity) ordered = d->ordered.capacity;
    size_t sorted = blend + 4096 < tr->capacity ? blend + 4096 : tr->capacity;
    size_t total = d->opaque.capacity + tr->capacity + d->ordered.capacity + d->cutout.capacity;
    if(punch + ordered + sorted >= total) return;
    d->opaque.capacity = total - punch - ordered - sorted;
    *tr = (dotr_field_packet_buffer_t){base + d->opaque.capacity, sorted, 0};
    d->ordered = (dotr_field_packet_buffer_t){base + total - punch - ordered, ordered, 0};
    d->cutout = (dotr_field_packet_buffer_t){base + total - punch, punch, 0};
}

/* Sea has no simultaneous shadow masks. Split their contiguous storage
 * for two reflected actors plus the ring and ship. A clipped strip's
 * parity vertex replaces a rejected corner, so full coverage bounds it. */
static void reflection_lists(dotr_battle_world_t *bank, dotr_scene_model_frame_t *s,
                             const dotr_practice_model_draw_t *actors[2], const field_lists_t *field) {
    if(!dotr_scene_spans_valid(s)) return;
    uint8_t *base = s->opaque.packets;
    size_t size = s->opaque.capacity;
    if(base + size != s->cutout.packets) return;
    size += s->cutout.capacity;
    if(base + size != s->ordered.packets) return;
    size += s->ordered.capacity;
    size_t punch = field->mirror_punch, subjects = field->mirror_opaque;
    size_t ordered = field->mirror_ordered;
    /* Allow the clipped reflection of the ring to split at the near plane. */
    punch += 12 * 1024;
    if(punch < 32*1024) punch = 32*1024;
    if(ordered < 128*1024) ordered = 128*1024;
    for(unsigned i = 0; i < 2; ++i)
        if(actors[i]) {
            ordered += 32u * actors[i]->blend_packets;
            punch += 32u * actors[i]->cutout_packets;
            subjects += 32u * actors[i]->opaque_packets;
        }
    if(size <= punch + ordered) return;
    /* The mirror retires before display actors record. Lend the empty
     * display tail for one or both secondary lists if the pair needs it. */
    dotr_field_packet_buffer_t *op = &bank->display.opaque;
    size_t lend = ordered;
    if(subjects > size - punch) lend += punch;
    if(subjects > size - punch - ordered && lend + 256*1024 <= op->capacity) {
        op->capacity -= lend;
        uint8_t *tail = (uint8_t *)op->packets + op->capacity;
        s->ordered = (dotr_field_packet_buffer_t){tail, ordered, 0};
        s->opaque.capacity = lend == ordered ? size - punch : size;
        s->cutout = (dotr_field_packet_buffer_t){
            lend == ordered ? base + s->opaque.capacity : tail + ordered, punch, 0};
        bank->borrowed = lend;
        return;
    }
    s->opaque.capacity = size - punch - ordered;
    s->cutout = (dotr_field_packet_buffer_t){base + s->opaque.capacity, punch, 0};
    s->ordered = (dotr_field_packet_buffer_t){base + size - ordered, ordered, 0};
}

/* The display drain invalidates the board palette. A reflected actor may
 * sample it before the HUD takes its ordinary frame loan. Sea uses no CLUT. */
static int warm_actor_colors(const dotr_practice_frame_sources_t *src,
                             const pvr_render_ticket_t *previous) {
    dotr_duel_window_assets_t *assets = &src->windows->assets;
    if(assets->active) return 0;
    int rc = complete(previous);
    if(rc) return rc;
    dotr_duel_window_view_t view;
    rc = dotr_duel_windows_acquire(assets, src->medium, &view);
    if(rc) return rc;
    rc = dotr_duel_windows_activate(assets, view.generation);
    int release = dotr_duel_windows_release(assets, view.generation);
    return release ? release : rc;
}

int dotr_battle_world_prepare(dotr_battle_world_t *bank, dotr_battle_room_t *room,
        const dotr_practice_frame_sources_t *src, const dotr_practice_frame_buffers_t *buffers,
        const pvr_render_ticket_t *previous, unsigned *ticks) {
    if(!bank || !room || !src || !buffers || !ticks || !src->windows || !src->model_scratch)
        return -EINVAL;
    if(!room->active || room->leaving || src->medium != room->medium) return -ESTALE;
    if(bank->failure) return bank->failure;
    if(bank->ready) return 0;
    int rc;
    if(!bank->recorded) {
        int colors = dotr_battle_field_palettes(room->stage);
        if(colors < 0) return colors;
        if(colors > 2 || (colors && room->first_bank < 2)) return -ENOSPC;
        bank->colors = colors;
        bank->sea = room->stage == 4;
        if(bank->sea) {
            if(colors) return -ENOTSUP;
            rc = warm_actor_colors(src, previous);
            if(rc) return rc;
        }
        rc = dotr_battle_frame_acquire(room, src->medium, &bank->held);
        if(rc) return rc;
        bank->display = (dotr_scene_model_frame_t){
            .opaque = empty(buffers->lists[DOTR_WORLD_OPAQUE]),
            .cutout = empty(buffers->lists[DOTR_WORLD_CUTOUT]),
            .ordered = empty(buffers->lists[DOTR_WORLD_ORDERED_FIELD]),
        };
        dotr_scene_model_frame_t scratch = {
            .opaque = empty(buffers->actor_coverage[0]),
            .cutout = empty(buffers->actor_coverage[1]),
            .ordered = empty(buffers->tint),
        };
        field_lists_t field = {0};
        rc = field_lists(&bank->held, &field);
        if(rc) return bank->failure = rc == -EAGAIN ? -EBUSY : rc;
        display_lists(bank, buffers, &field);
        extend_masks(&scratch, buffers);
        if(bank->sea) {
            const dotr_practice_model_draw_t *reflected[2];
            rc = dotr_practice_actor_reflections(&bank->held, reflected);
            if(!rc) reflection_lists(bank, &scratch, reflected, &field);
            /* Only the small water target uses the reduced strips. Keep
             * the selected texture phase and the full packet reservation.
             * The matching skin schedule belongs to the same frame lease.
             * Recording consumes the draw copies synchronously. */
            dotr_practice_model_draw_t distant[2];
            for(unsigned i=0; !rc && i<2; ++i) {
                const dotr_practice_model_draw_t *draw = reflected[i];
                /* Texture previews share the base geometry but the optional
                 * reduced strips are stored only on the leased base draw. */
                const dotr_practice_model_draw_t *base = bank->held.actors[i];
                if(!draw || !base || !base->board_lod) continue;
                const dotr_practice_actor_mesh_t *mesh = dotr_practice_actor_slot_mesh(
                    bank->held.owners[i], bank->held.actor_leases[i]);
                if(dotr_practice_actor_mesh_draw(mesh) != base || draw->mesh.actor != base->mesh.actor)
                    return bank->failure = -ESTALE;
                distant[i] = *draw;
                distant[i].mesh.actor = base->board_lod;
                distant[i].packed = dotr_practice_actor_board_skin(mesh);
                reflected[i] = &distant[i];
            }
            if(!rc) rc = dotr_sea_record(&bank->pass.sea, bank->held.fields, bank->held.lease,
                reflected, src->model_scratch, &bank->display, &scratch,
                DOTR_SEA_WAVES, dotr_u32_float(*ticks) / 30.0f);
            if(!rc && !SzModel_GetPauseFlag(8)) ++*ticks;
        } else {
            rc = dotr_battle_shadow_record(&bank->pass.shadow, &bank->held,
                                          src->model_scratch, &bank->display, &scratch);
        }
        /* The original draw has side effects. Retry only the GPU phase. */
        if(rc) return bank->failure = rc == -EAGAIN ? -EBUSY : rc;
        bank->recorded = true;
    }
    rc = bank->sea ? dotr_sea_resolve(&bank->pass.sea, previous, &bank->display)
                   : dotr_battle_shadow_resolve(&bank->pass.shadow, previous);
    if(!rc) {
        /* Sea disables fog on most scenery. If no submitted surface owns
         * the PVR fog colour, use the first fogged fighter's live settings.
         * The retained snapshot does not advance pose or texture clocks. */
        if(bank->sea && !bank->display.has_fog) {
            for(unsigned i = 0; i < 2; ++i) {
                const dotr_practice_model_draw_t *actor = bank->held.actors[i];
                dotr_retained_draw_inputs_t input;
                if(!actor || !dotr_szmodel_capture_retained_draw(actor->asset->slot, &input, &actor->source))
                    continue;
                const dotr_practice_light_state_t *light = &input.lighting.light;
                if(input.lighting.suppress_base_draw || !(light->depth_fog || light->height_fog))
                    continue;
                memcpy(bank->display.fog_rgba, light->fog_rgba, sizeof bank->display.fog_rgba);
                bank->display.has_fog = true;
                break;
            }
        }
        bank->display.opaque.capacity += bank->borrowed;
        bank->borrowed = 0;
        bank->ready = true;
    }
    else if(rc != -EAGAIN) bank->failure = rc;
    return rc;
}

int dotr_battle_world_activate(const dotr_battle_world_t *bank, const dotr_practice_hud_frame_t *hud) {
    if(!bank || !bank->ready || !hud || !hud->windows) return -EINVAL;
    if(!bank->colors) return 0;
    /* D38 hides the panel from case 1 until case 7. Never overwrite the
     * top banks underneath a visible panel. Actor banks 0/1 stay valid. */
    if(hud->visible) return -ENOSPC;
    hud->windows->panel_palettes_active = false;
    return dotr_battle_fields_activate(bank->held.fields, bank->held.lease);
}

int dotr_battle_world_submitted(dotr_battle_world_t *bank, int status, const pvr_render_ticket_t *ticket) {
    const uint64_t producer = bank->sea ? bank->pass.sea.producer.id : bank->pass.shadow.producer.id;
    if(status || !ticket || ticket->id <= producer || ticket->to_texture || ticket->id <= bank->reader.id) {
        bank->uncertain = true;
        return bank->failure = status ? status : -EPROTO;
    }
    bank->reader = *ticket;
    return 0;
}

int dotr_battle_world_retire(dotr_battle_world_t *bank) {
    if(!bank) return -EINVAL;
    if(bank->uncertain) return bank->failure;
    int rc = complete(&bank->reader);
    if(rc) return rc;
    if(bank->sea)
        rc = dotr_sea_retire(&bank->pass.sea, bank->reader.id ? &bank->reader : NULL, true);
    else
        rc = dotr_battle_shadow_close(&bank->pass.shadow);
    if(rc) return rc;
    bank->reader = (pvr_render_ticket_t){0};
    if(bank->held.lease && (rc = dotr_battle_frame_release(&bank->held))) return rc;
    *bank = (dotr_battle_world_t){0};
    return 0;
}
