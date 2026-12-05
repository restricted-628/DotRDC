#include "boot_card_room.h"
#include "native_pvr.h"
#include "card_assets.generated.h"
#include "card_frame_io.h"
#include "card_text_io.h"
#include "screen_quad.h"
#include "sha256.h"
#include <dc/cdrom.h>
#include <kos/thread.h>
#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

extern int32_t SzFile_DoRequestS(void);

typedef struct {
    dotr_card_text_scene_t scene;
    dotr_card_text_io_t text;
    dotr_card_frame_io_t atlas;
    dotr_card_text_source_t source;
    dotr_card_retained_t *cache[4];
    pvr_poly_hdr_t fade;
    uint32_t medium, observed;
    int listener;
    bool scene_open, issuing, submitted;
    _Alignas(32) uint8_t staging[131072];
} boot_room_t;

static boot_room_t *room;

static int matching_digest(const void *data, size_t bytes, const uint8_t expected[32]) {
    ovl_sha256_t hash;
    uint8_t actual[32];
    ovl_sha256_init(&hash);
    ovl_sha256_update(&hash, data, bytes);
    ovl_sha256_final(&hash, actual);
    return !memcmp(actual, expected, sizeof(actual));
}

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
        next->source = (dotr_card_text_source_t) {
            .path = "UI/CARDTEXT.PVR", .package_bytes = card_text_package_bytes,
            .assets = card_text_assets, .asset_count = sizeof(card_text_assets)/sizeof(card_text_assets[0]),
            .staging = next->staging, .staging_bytes = sizeof(next->staging),
            .verify = matching_digest
        };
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
        int status = dotr_card_text_close(&room->scene);
        if(status < 0) return status;
        room->scene_open = false;
        for(unsigned i = 0; i < 4; ++i)
            if(room->cache[i]) room->cache[i]->asset = NULL;
    }
    /* This retained boot room is the sole palette user of the admitted
     * display profile. The preceding display ticket has already retired. */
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
    pvr_poly_compile(&room->fade, &context);
    return 0;
}

static void pump_files(void) {
    SzFile_DoRequestS();
    thd_pass();
}

static int prepare(const dotr_card_popups_t *popups) {
    int status = open_room();
    if(status < 0) return status;
    if(!room->scene.frame.atlas.vram) {
        /* Select one transport for the lifetime of this reservation. The
         * comparison build surfaces terminal direct-transfer errors intact. */
#if defined(DOTR_COMPARE_DIRECT_CARD_ATLAS) && DOTR_COMPARE_DIRECT_CARD_ATLAS
        status = dotr_card_frame_read(&room->atlas, &room->scene, room->medium);
        void (*progress)(void) = thd_pass;
#else
        status = dotr_card_frame_read_staged(&room->atlas, &room->scene, room->medium,
                                             room->staging, sizeof(room->staging));
        void (*progress)(void) = pump_files;
#endif
        if(status < 0) return status;
        while((status = dotr_card_frame_poll(&room->atlas, medium())) == -EAGAIN)
            progress();
        if(status < 0) return status;
    }
    /* Only cache commands for real occupied source slots. Stable commands
     * survive CPU staging reuse and repeated presentations of the same bank. */
    for(unsigned i = 0; i < popups->count; ++i) {
        if(dotr_card_popup_is_saving(&popups->dialogs[i])) {
            status = dotr_card_frame_load_vmu(&room->scene.frame);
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
    while((status = dotr_card_text_prepare(&room->text, &room->scene, &room->source, popups))
            == -EAGAIN) pump_files();
    if(status < 0) return status;
    return medium() == room->medium ? 0 : -ESTALE;
}

int dotr_boot_card_present(const dotr_boot_layer_t *layer, pvr_render_ticket_t *ticket) {
    if(!layer || !ticket || !layer->popups.count || layer->popups.count > 4 ||
       layer->fade_count > 2) return -EINVAL;
    int status = prepare(&layer->popups);
    while(status == -ESTALE && room && medium() != room->medium)
        status = prepare(&layer->popups);
    if(status < 0) return status;
    /* One ordered UI scene. The black PVR background plane supplies the
     * source clear without a full-screen opaque polygon at foreground depth. */
    dotr_pvr_prepare_ordered();
    status = dotr_card_text_begin(&room->scene);
    if(status < 0) return status;
    room->issuing = true;
    if(pvr_list_begin(PVR_LIST_TR_POLY) < 0) return -EIO;
    for(unsigned i = 0; i < layer->popups.count; ++i) {
        const dotr_card_popup_t *popup = &layer->popups.dialogs[i];
        status = dotr_card_popup_replay(&room->scene, popup, layer->tick,
                                        layer->popups.selection, room->cache[popup->slot]);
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
    if(room->scene_open) {
        int status = dotr_card_text_close(&room->scene);
        if(status < 0) return status;
        room->scene_open = false;
    }
    if(cdrom_media_event_handler_remove(room->listener) < 0) return errno ? -errno : -EIO;
    for(unsigned i = 0; i < 4; ++i) free(room->cache[i]);
    free(room);
    room = NULL;
    return 0;
}
