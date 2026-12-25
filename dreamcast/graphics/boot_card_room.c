#include "boot_card_room.h"
#include "battle_feedback.h"
#include "native_pvr.h"
#include "card_assets.generated.h"
#include "vmu_picker_draw.h"
#ifdef DOTR_DC_VMU_FILE_PICKER
#include "vmu_picker_pixels.generated.h"
#endif
#include "card_frame_io.h"
#include "card_text_io.h"
#include "screen_quad.h"
#include <dc/cdrom.h>
#include <kos/thread.h>
#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

extern int32_t SzFile_DoRequestS(void);

static const dotr_card_text_source_t source = {
    .package_bytes = card_text_package_bytes,
    .assets = card_text_assets, .asset_count = sizeof(card_text_assets)/sizeof(card_text_assets[0])
};

const dotr_card_text_source_t *dotr_card_catalogue(void) { return &source; }
const uint32_t *dotr_card_palette(void) { return card_text_palette; }

typedef struct {
    dotr_card_text_scene_t scene;
    dotr_card_frame_io_t atlas;
    dotr_card_retained_t *cache[4];
    _Alignas(32) dotr_screen_fade_t fade;
    uint32_t medium, observed;
    int listener;
    bool scene_open, issuing, submitted;
    pvr_txr_surface_t picker_font;
    uint32_t picker_revision;
    int picker_focus;
    unsigned picker_sequence;
    bool picker_cached;
#ifdef DOTR_DC_VMU_FILE_PICKER
    dotr_vmu_picker_draw_t picker;
    dotr_battle_feedback_t map;
    _Alignas(32) dotr_screen_fade_t backdrop;
    bool map_prepared;
#endif
#if defined(DOTR_COMPARE_STAGED_CARD_ATLAS) && DOTR_COMPARE_STAGED_CARD_ATLAS
    _Alignas(32) uint8_t atlas_bytes[DOTR_CARD_FRAME_BYTES];
#endif
} boot_room_t;

static boot_room_t *room;

static uint32_t medium(void) {
    return __atomic_load_n(&room->observed, __ATOMIC_ACQUIRE);
}

static void changed(const cdrom_media_event_t *event, void *context) {
    boot_room_t *owner = context;
    /* Notifications are serialized by the drive monitor. The callback never
     * touches a scene, reference count or file request. */
    __atomic_store_n(&owner->observed, event->current.sequence, __ATOMIC_RELEASE);
}

/* A failed DISPLAYED wait and render retirement have independent results.
 * Only a successful tracked finish establishes a pollable identity. */
int dotr_boot_card_retire(void) {
    if(!room) return 0;
    if(room->issuing) return -EBUSY;
    if(!room->submitted) return 0;
    int status = dotr_card_text_retire(&room->scene);
    if(!status) room->submitted = false;
    return status == -EAGAIN ? -EBUSY : status;
}

static int open_room(void) {
    if(!room) {
        boot_room_t *next = memalign(32, sizeof(*next));
        if(!next) return -ENOMEM;
        memset(next, 0, sizeof(*next));
        next->listener = cdrom_media_event_handler_add(changed, next);
        if(next->listener < 0) {
            int error = errno ? -errno : -EIO;
            free(next);
            return error;
        }
        room = next;
    }
    int retired = dotr_boot_card_retire();
    if(retired < 0) return retired;
    uint32_t current = medium();
    if(room->scene_open && current == room->medium) return 0;
    if(room->scene_open) {
        int status = dotr_card_text_cancel(&room->scene);
        if(status < 0) return status;
        status = dotr_card_text_close(&room->scene);
        if(status < 0) return status;
        room->scene_open = false;
        room->picker_cached = false;
        if(room->picker_font.vram)
            pvr_txr_surface_release(&room->picker_font);
        for(unsigned i = 0; i < 4; ++i)
            if(room->cache[i]) room->cache[i]->asset = NULL;
    }
    /* The modal borrows entries 0..15. Display invalidates world palette
     * reuse before this call and closes the room before world resubmission. */
    int status = dotr_card_text_open(&room->scene, 0, card_text_palette);
    if(status < 0) return status;
    room->scene_open = true;
    room->medium = current;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_ENABLE;
    dotr_prepare_screen_fade(&room->fade, &context);
    return 0;
}

static void pump_files(void) {
    SzFile_DoRequestS();
    thd_pass();
}

static int prepare(const dotr_vmu_layer_t *layer) {
    const dotr_card_popups_t *popups = &layer->popups;
    int status = open_room();
    if(status < 0) return status;
    if(!room->scene.frame.atlas.vram) {
        /* One writer per reservation; never retry a direct error via staging. */
#if !defined(DOTR_COMPARE_STAGED_CARD_ATLAS) || !DOTR_COMPARE_STAGED_CARD_ATLAS
        status = dotr_card_frame_read(&room->atlas, &room->scene, room->medium);
        void (*progress)(void) = thd_pass;
#else
        status = dotr_card_frame_read_staged(&room->atlas, &room->scene, room->medium,
                                             room->atlas_bytes, sizeof(room->atlas_bytes));
        void (*progress)(void) = pump_files;
#endif
        if(status < 0) return status;
        while((status = dotr_card_frame_poll(&room->atlas, medium())) == -EAGAIN)
            progress();
        if(status < 0) return status;
    }
#ifdef DOTR_DC_VMU_FILE_PICKER
    if(layer->pick) {
        status = dotr_card_text_cancel(&room->scene);
        if(status < 0) return status;
        if(!room->picker_font.vram) {
            /* Both text paths use the exact original font palette. */
            if(memcmp(card_text_palette, dotr_vmu_picker_palette,
                      sizeof(card_text_palette)))
                return -EINVAL;
            if(pvr_txr_surface_alloc(&room->picker_font, 128, 128,
                                     PVR_TXR_SURFACE_PAL4BPP, PVR_TXR_SURFACE_TWIDDLED,
                                     false) < 0)
                return errno ? -errno : -EIO;
            status = dotr_card_surface_upload(&room->picker_font, dotr_vmu_font_pixels,
                                              sizeof(dotr_vmu_font_pixels));
            if(status < 0) {
                pvr_txr_surface_release(&room->picker_font);
                return status;
            }
        }
        status = dotr_card_frame_load_vmu(&room->scene.frame);
        if(status < 0) return status;
        /* While choosing a VMU, the highlight is a display-local selected_card. */
        int focus = layer->focus >= 0 ? layer->focus : -2 - layer->picker.selected_card;
        if(!room->picker_cached || room->picker_sequence != layer->sequence ||
           room->picker_revision != layer->picker.revision || room->picker_focus != focus) {
            dotr_vmu_picker_layout_t layout;
            room->picker_cached = false;
            status = dotr_vmu_picker_layout(&layout, &layer->picker, layer->focus);
            if(status < 0) return status;
            status = dotr_vmu_picker_prepare(&room->picker, &layout,
                    room->picker_font.vram, room->scene.bank, room->scene.frame.vmu.vram,
                    &room->scene.frame);
            if(status < 0) return status;
            room->picker_revision = layer->picker.revision;
            room->picker_focus = focus;
            room->picker_sequence = layer->sequence;
            room->picker_cached = true;
        }
        return medium() == room->medium ? 0 : -ESTALE;
    }
    room->picker_cached = false;
    if(room->picker_font.vram)
        pvr_txr_surface_release(&room->picker_font);
#endif
    /* Only cache commands for real occupied source slots. Stable commands
     * survive repeated presentations of the same bank. */
    for(unsigned i = 0; i < popups->count; ++i) {
        if(dotr_card_popup_is_saving(&popups->dialogs[i])) {
            status = dotr_card_frame_load_saving(&room->scene.frame);
            if(status < 0) return status;
        }
        unsigned slot = popups->dialogs[i].slot;
        if(slot >= 4) return -EINVAL;
        if(!room->cache[slot]) {
            room->cache[slot] = memalign(32, sizeof(*room->cache[slot]));
            if(!room->cache[slot]) return -ENOMEM;
            memset(room->cache[slot], 0, sizeof(*room->cache[slot]));
        }
    }
    while((status = dotr_card_text_prepare(&room->scene, &source, popups)) == -EAGAIN) {
        /* Let an earlier queued reader release the drive on contention. */
        pump_files();
        if(medium() != room->medium) {
            while((status = dotr_card_text_cancel(&room->scene)) == -EAGAIN)
                thd_pass();
            return status < 0 ? status : -ESTALE;
        }
    }
    if(status < 0) return status;
    return medium() == room->medium ? 0 : -ESTALE;
}

#ifdef DOTR_DC_VMU_FILE_PICKER
static int prepare_map(void) {
    if(room->map_prepared) return 0;
    pvr_txr_surface_t *image = &room->map.image;
    if(!image->vram && pvr_txr_surface_alloc(image, 640, 512, PVR_TXR_SURFACE_RGB565,
                             PVR_TXR_SURFACE_STRIDE, false) < 0) {
        /* A fragmented texture heap must not prevent saving. Never retry
         * from a later frame that already contains the dialog. */
        if(errno != ENOMEM) return errno ? -errno : -EIO;
        room->map_prepared = true;
        return 0;
    }
    int status = dotr_save_map_capture(&room->map);
    if(status < 0) return status;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(image),
                     1024, 512, image->vram, PVR_FILTER_NEAREST);
    c.gen.culling = PVR_CULLING_NONE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.txr.alpha = PVR_TXRALPHA_DISABLE;
    c.txr.env = PVR_TXRENV_MODULATE;
    c.blend.src = PVR_BLEND_ONE;
    c.blend.dst = PVR_BLEND_ZERO;
    dotr_prepare_screen_fade(&room->backdrop, &c);
    room->map_prepared = true;
    return 0;
}
#endif

int dotr_boot_card_present(const dotr_boot_layer_t *layer, pvr_render_ticket_t *ticket) {
    if(!layer || !ticket || layer->layer.popups.count > 4 || layer->fade_count > 2 ||
       (!layer->layer.popups.count && !layer->layer.pick)) return -EINVAL;
    const dotr_vmu_layer_t *ui = &layer->layer;
#ifndef DOTR_DC_VMU_FILE_PICKER
    if(ui->pick) return -ENOTSUP;
#endif
    int status = prepare(ui);
    while(status == -ESTALE && room && medium() != room->medium)
        status = prepare(ui);
    if(status < 0) return status;
#ifdef DOTR_DC_VMU_FILE_PICKER
    if(ui->campaign_save) {
        status = prepare_map();
        if(status < 0) return status;
        if(room->map.image.vram) pvr_txr_set_stride(640);
    }
#endif
    dotr_pvr_prepare_ordered();
    status = dotr_card_text_begin(&room->scene);
    if(status < 0) return status;
    room->issuing = true;
    if(pvr_list_begin(PVR_LIST_TR_POLY) < 0) return -EIO;
#ifdef DOTR_DC_VMU_FILE_PICKER
    if(ui->campaign_save && room->map.image.vram &&
       dotr_submit_screen_quad(&room->backdrop, 0xff808080u) < 0)
        return -EIO;
    if(ui->pick) {
        status = dotr_vmu_picker_submit(&room->picker);
        if(status < 0) return status;
    }
#endif
    for(unsigned i = 0; i < ui->popups.count; ++i) {
        const dotr_card_popup_t *popup = &ui->popups.dialogs[i];
        status = dotr_card_popup_replay(&room->scene, popup, layer->tick,
                                        ui->popups.selection, room->cache[popup->slot]);
        if(status < 0) return status;
    }
    for(unsigned i = 0; i < layer->fade_count; ++i) {
        const dotr_fade_color_t *fade = &layer->fades[i];
        if(!fade->opacity) continue;
        uint32_t a = (fade->opacity * 255u + 64u) >> 7;
        uint32_t argb = a << 24 | (uint32_t)fade->red << 16 |
                        (uint32_t)fade->green << 8 | fade->blue;
        if(dotr_submit_screen_quad(&room->fade, argb) < 0) return -EIO;
    }
    if(pvr_list_finish() < 0) return -EIO;
    status = dotr_card_text_finish(&room->scene, ticket);
    if(status < 0) return status;
    room->issuing = false;
    room->submitted = true;
    if(pvr_render_ticket_wait(ticket, PVR_RENDER_STAGE_DISPLAYED, 5000) < 0)
        return errno ? -errno : -EIO;
    return dotr_boot_card_retire();
}

int dotr_boot_card_close(void) {
    if(!room) return 0;
    int retired = dotr_boot_card_retire();
    if(retired < 0) return retired;
#ifdef DOTR_DC_VMU_FILE_PICKER
    int status_map = dotr_battle_feedback_retire(&room->map);
    if(status_map < 0) return status_map;
#endif
    if(room->scene_open) {
        int status = dotr_card_text_cancel(&room->scene);
        if(status < 0) return status;
        status = dotr_card_text_close(&room->scene);
        if(status < 0) return status;
        room->scene_open = false;
    }
    if(room->picker_font.vram)
        pvr_txr_surface_release(&room->picker_font);
    if(cdrom_media_event_handler_remove(room->listener) < 0) return errno ? -errno : -EIO;
    for(unsigned i = 0; i < 4; ++i) free(room->cache[i]);
    free(room);
    room = NULL;
    return 0;
}
