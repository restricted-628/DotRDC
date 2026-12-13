#include "card_text.h"
#include "ready_texture_read.h"
#include "native_pvr.h"
#include <errno.h>
#include <string.h>

enum { CLOSED, READY, ISSUING, SUBMITTED, UNKNOWN, ATLAS_TRANSFER, TEXT_TRANSFER };

static int pvr_error(void) {
    return errno ? -errno : -EIO;
}

int dotr_card_text_open(dotr_card_text_scene_t *scene, unsigned bank,
                        const uint32_t palette[16]) {
    if(!scene || !palette || bank >= 64) return -EINVAL;
    if(scene->state != CLOSED) return -EBUSY;
    if(pvr_set_pal_entries(16 * bank, palette, 16) < 0) return pvr_error();
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    return dotr_card_text_attach(scene, bank);
}

int dotr_card_text_attach(dotr_card_text_scene_t *scene, unsigned bank) {
    if(!scene || bank >= 64) return -EINVAL;
    if(scene->state != CLOSED) return -EBUSY;
    scene->bank = bank;
    scene->state = READY;
    return 0;
}

static int finish_text(dotr_card_text_scene_t *scene, int status) {
    dotr_card_text_slot_t *slot = &scene->slots[scene->pending_slot];
    if(status)
        pvr_txr_surface_release(&slot->surface);
    else
        slot->asset = scene->pending;
    scene->pending = NULL;
    scene->state = READY;
    return status;
}

int dotr_card_text_cancel(dotr_card_text_scene_t *scene) {
    if(!scene) return -EINVAL;
    if(!scene->pending) return 0;
    int rc = dotr_ready_texture_drain(&scene->read);
    if(rc) return rc;
    finish_text(scene, -ECANCELED);
    return 0;
}

int dotr_card_text_load(dotr_card_text_scene_t *scene, unsigned slot,
                        const dotr_card_text_asset_t *asset, size_t package_bytes) {
    if(!scene || slot >= 4 || !asset) return -EINVAL;
    dotr_card_text_slot_t *target = &scene->slots[slot];
    if(scene->pending) {
        if(scene->pending_slot != slot || scene->pending != asset) return -EBUSY;
    } else {
        if(scene->state != READY) return -EBUSY;
        if(target->asset == asset) return 0;
        const size_t bytes = (size_t)asset->texture_width * asset->texture_height / 2;
        if(bytes != asset->extent.logical_bytes || bytes != asset->extent.stored_bytes ||
           !bytes || bytes % DOTR_MODEL_SECTOR_BYTES)
            return -EINVAL;
        if(target->asset) {
            pvr_txr_surface_release(&target->surface);
            target->asset = NULL;
        }
        if(pvr_txr_surface_alloc(&target->surface, asset->texture_width,
                asset->texture_height, PVR_TXR_SURFACE_PAL4BPP,
                PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return pvr_error();
        scene->pending = asset;
        scene->pending_slot = slot;
        scene->state = TEXT_TRANSFER;
    }
    int rc = dotr_ready_texture_step(&scene->read, "/cd/UI/CARDTEXT.PVR",
                                      package_bytes, &asset->extent, &target->surface, 0);
    return rc == -EAGAIN ? rc : finish_text(scene, rc);
}

int dotr_card_frame_reserve(dotr_card_text_scene_t *scene, uint32_t medium,
                            dotr_card_frame_transfer_t *transfer) {
    if(!scene || !transfer) return -EINVAL;
    if(scene->state != READY) return -EBUSY;
    if(scene->frame.atlas.vram) return -EALREADY;
    if(scene->atlas_generation == UINT64_MAX) return -EOVERFLOW;
    pvr_txr_surface_t *surface = &scene->frame.atlas;
    if(pvr_txr_surface_alloc(surface, 64, 64, PVR_TXR_SURFACE_ARGB1555,
                             PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return pvr_error();
    scene->atlas_medium = medium;
    scene->state = ATLAS_TRANSFER;
    *transfer = (dotr_card_frame_transfer_t) {
        .owner = scene, .destination = surface->vram, .bytes = surface->byte_size,
        .medium = medium, .generation = ++scene->atlas_generation
    };
    return 0;
}

int dotr_card_frame_retired(dotr_card_text_scene_t *scene,
                            const dotr_card_frame_transfer_t *transfer,
                            uint32_t current_medium, size_t transferred, int status) {
    if(!scene || !transfer || status > 0) return -EINVAL;
    pvr_txr_surface_t *surface = &scene->frame.atlas;
    if(scene->state != ATLAS_TRANSFER || transfer->owner != scene ||
       transfer->generation != scene->atlas_generation ||
       transfer->medium != scene->atlas_medium || transfer->destination != surface->vram ||
       transfer->bytes != surface->byte_size)
        return -ESTALE;
    if(status == -EINPROGRESS || status == -EAGAIN) return -EAGAIN;
    if(!status && current_medium != transfer->medium) status = -ESTALE;
    if(!status && transferred != transfer->bytes) status = -EIO;
    if(status < 0)
        pvr_txr_surface_release(surface);
    else
        dotr_card_frame_compile(&scene->frame);
    scene->state = READY;
    return status;
}

int dotr_card_frame_unload(dotr_card_text_scene_t *scene) {
    if(!scene || scene->state != READY) return -EBUSY;
    if(scene->frame.atlas.vram) pvr_txr_surface_release(&scene->frame.atlas);
    return 0;
}

int dotr_card_frame_upload(dotr_card_text_scene_t *scene, const void *source, size_t bytes) {
    if(!scene || scene->state != READY) return -EBUSY;
    if(scene->frame.atlas.vram) return -EALREADY;
    return dotr_card_frame_init(&scene->frame, source, bytes);
}

static dotr_card_window_t card_window(const dotr_card_popup_t *popup,
                                      const dotr_card_text_asset_t *asset) {
    int width = asset->width + 24;
    int height = asset->height + (popup->kind == 20 ? 24 : popup->kind == 21 ? 52 : 60);
    if(dotr_card_popup_is_saving(popup)) height += 40;
    return (dotr_card_window_t) {
        320 + (popup->kind == 22 ? 0 : popup->dx), 224 + popup->dy - height/2,
        popup->kind == 22 && width < 346 ? 346 : width, height
    };
}

int dotr_card_text_begin(dotr_card_text_scene_t *scene) {
    if(!scene || scene->state != READY) return -EBUSY;
    pvr_scene_begin();
    if(dotr_pvr_enter_ordered_pass() < 0) {
        scene->state = UNKNOWN;
        return pvr_error();
    }
    scene->state = ISSUING;
    return 0;
}

static int card_message(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                        dotr_card_commands_t *commands) {
    if(!scene || !popup || popup->slot >= 4 || popup->kind < 20 || popup->kind > 22)
        return -EINVAL;
    if(scene->state != ISSUING && !(commands && scene->state == READY)) return -EBUSY;
    const dotr_card_text_slot_t *slot = &scene->slots[popup->slot];
    const dotr_card_text_asset_t *asset = slot->asset;
    if(!asset || asset->message != popup->message) return -ESTALE;
    dotr_card_window_t window = card_window(popup, asset);
    int x = window.center - asset->width / 2, y = window.top + 16;
    /* The GS packet's XY fields are unsigned 12.4. Outside this domain its
     * endpoints wrap. These coordinates need the original wrapped route. */
    if(x < -1728 || y < -1824 || x + asset->width >= 4096 - 1728 ||
       y + asset->height >= 4096 - 1824) return -ERANGE;
    int left = x < 0 ? 0 : x;
    int top = y < 0 ? 0 : y;
    int right = x + asset->width, bottom = y + asset->height;
    if(right > 640) right = 640;
    if(bottom > 448) bottom = 448;
    if(left >= right || top >= bottom) return 0;

    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY,
        PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(scene->bank),
        asset->texture_width, asset->texture_height, slot->surface.vram, PVR_FILTER_NONE);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.txr.env = PVR_TXRENV_REPLACE;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    context.blend.src = PVR_BLEND_SRCALPHA;
    context.blend.dst = PVR_BLEND_INVSRCALPHA;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;

    _Alignas(32) pvr_poly_hdr_t header;
    _Alignas(32) pvr_vertex_t vertices[4];
    pvr_poly_compile(&header, &context);
    for(unsigned i = 0; i < 4; ++i) {
        int sx = i & 1 ? right : left;
        int sy = i & 2 ? bottom : top;
        vertices[i] = (pvr_vertex_t) {
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = sx, .y = sy + 16, .z = 0xffffff * 0x1p-24f,
            .u = (sx - x) * asset->scale_u, .v = (sy - y) * asset->scale_v, .argb = 0xffffffff
        };
    }
    return dotr_card_emit(commands, &header, vertices);
}

int dotr_card_text_draw(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup) {
    return card_message(scene, popup, NULL);
}

static int card_composite(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                          unsigned selection, dotr_card_commands_t *commands) {
    if(!scene || !popup || selection > 1 || popup->slot >= 4 ||
       popup->kind < 20 || popup->kind > 22) return -EINVAL;
    if(scene->state != ISSUING && !(commands && scene->state == READY)) return -EBUSY;
    const dotr_card_text_asset_t *asset = scene->slots[popup->slot].asset;
    if(!asset || asset->message != popup->message) return -ESTALE;
    if(!scene->frame.atlas.vram) return -ENOENT;
    dotr_card_window_t window = card_window(popup, asset);
    int left = window.center - window.width / 2 - 4;
    if(left <= -1728 || window.top <= -1824 || left + window.width + 8 > 2368 ||
       window.top + window.height + 8 > 2272) return -ERANGE;
    int result = dotr_card_frame_before(&scene->frame, &window, commands);
    if(!result) result = card_message(scene, popup, commands);
    if(!result) result = dotr_card_frame_after(&scene->frame, &window, popup->kind,
                                               selection, commands);
    return result;
}

static int compose_dialog(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                          unsigned tick, unsigned selection, dotr_card_commands_t *commands) {
    int result = card_composite(scene, popup, selection, commands);
    if(result || !dotr_card_popup_is_saving(popup)) return result;
    dotr_card_window_t window = card_window(popup, scene->slots[popup->slot].asset);
    return dotr_card_frame_saving(&scene->frame, &window, tick, commands);
}

int dotr_card_popup_draw(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                         unsigned tick, unsigned selection) {
    return compose_dialog(scene, popup, tick, selection, NULL);
}

int dotr_card_popup_pack(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                         unsigned tick, unsigned selection, dotr_card_commands_t *commands) {
    if(!scene || !commands) return -EINVAL;
    if(scene->state != READY) return -EBUSY;
    commands->bytes = 0;
    int rc = compose_dialog(scene, popup, tick, selection, commands);
    if(rc) commands->bytes = 0;
    return rc;
}

int dotr_card_popup_replay(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                           unsigned tick, unsigned selection, dotr_card_retained_t *retained) {
    if(!scene || !popup || !retained || popup->slot >= 4 || selection > 1) return -EINVAL;
    if(scene->state != ISSUING) return -EBUSY;
    const dotr_card_text_slot_t *slot = &scene->slots[popup->slot];
    if(!slot->asset || slot->asset->message != popup->message) return -ESTALE;
    if(!scene->frame.atlas.vram) return -ENOENT;
    unsigned selected = popup->kind == 22 ? selection : 0;
    if(retained->asset != slot->asset || retained->text_address != slot->surface.vram ||
       retained->atlas_address != scene->frame.atlas.vram || retained->bank != scene->bank ||
       retained->selection != selected ||
       memcmp(popup, &retained->popup, sizeof(*popup))) {
        retained->asset = NULL;
        retained->commands.bytes = 0;
        int result = card_composite(scene, popup, selection, &retained->commands);
        if(result < 0) return result;
        retained->asset = slot->asset;
        retained->text_address = slot->surface.vram;
        retained->atlas_address = scene->frame.atlas.vram;
        retained->bank = scene->bank;
        retained->popup = *popup;
        retained->selection = selected;
    }
    size_t bytes = retained->commands.bytes;
    if(dotr_card_popup_is_saving(popup)) {
        size_t header_offset = retained->commands.header_offset;
        dotr_card_window_t window = card_window(popup, slot->asset);
        int status = dotr_card_frame_saving(&scene->frame, &window, tick, &retained->commands);
        size_t total = retained->commands.bytes;
        /* Keep the static window cached. Overwrite the animation tail next frame. */
        retained->commands.bytes = bytes;
        retained->commands.header_offset = header_offset;
        if(status < 0) return status;
        bytes = total;
    }
    if(bytes && pvr_prim(retained->commands.data, bytes) < 0)
        return pvr_error();
    return 0;
}

int dotr_card_text_finish(dotr_card_text_scene_t *scene, pvr_render_ticket_t *ticket) {
    if(!scene || scene->state != ISSUING || !ticket) return -EINVAL;
    if(pvr_scene_finish_tracked(&scene->ticket) < 0) {
        scene->state = UNKNOWN;
        return pvr_error();
    }
    *ticket = scene->ticket;
    scene->state = SUBMITTED;
    return 0;
}

int dotr_card_text_retire(dotr_card_text_scene_t *scene) {
    if(!scene || scene->state != SUBMITTED) return -EBUSY;
    pvr_render_stage_t stage;
    if(pvr_render_ticket_get_stage(&scene->ticket, &stage) < 0) return pvr_error();
    if(stage < PVR_RENDER_STAGE_COMPLETE) return -EAGAIN;
    scene->state = READY;
    return 0;
}

int dotr_card_text_close(dotr_card_text_scene_t *scene) {
    if(!scene || scene->state != READY) return -EBUSY;
    for(unsigned i = 0; i < 4; ++i) {
        if(scene->slots[i].asset) {
            pvr_txr_surface_release(&scene->slots[i].surface);
            scene->slots[i].asset = NULL;
        }
    }
    dotr_card_frame_unload(scene);
    pvr_txr_surface_release(&scene->frame.vmu);
    pvr_txr_surface_release(&scene->frame.spiral);
    scene->state = CLOSED;
    return 0;
}
