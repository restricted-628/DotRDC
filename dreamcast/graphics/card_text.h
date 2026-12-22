#ifndef DOTR_CARD_TEXT_H
#define DOTR_CARD_TEXT_H

#include <dc/pvr.h>
#include "dreamcast/card_popup.h"
#include "model_range.h"
#include "vram_read.h"
#include "card_frame.h"

typedef struct {
    uint16_t message, width, height, texture_width, texture_height;
    float scale_u, scale_v;
    dotr_model_extent_t extent;
} dotr_card_text_asset_t;

typedef struct {
    const dotr_card_text_asset_t *asset;
    pvr_txr_surface_t surface;
} dotr_card_text_slot_t;

typedef struct {
    dotr_card_text_slot_t slots[4];
    dotr_vram_read_t read;
    const dotr_card_text_asset_t *pending;
    unsigned pending_slot;
    dotr_card_frame_t frame;
    pvr_render_ticket_t ticket;
    uint64_t atlas_generation;
    uint32_t atlas_medium;
    unsigned bank, state;
} dotr_card_text_scene_t;

/* Serialized boot display owner. Zero initialize. Open on a drained PVR with
 * authority to select the global palette format and reserve one 16-entry bank.
 * Keep ARGB8888 active and the granted entries immutable through close. */
int dotr_card_text_open(dotr_card_text_scene_t *scene, unsigned bank,
                        const uint32_t palette[16]);
/* A world renderer supplies its own palette binding and render retirement.
 * Build into CPU storage only; the caller pins both textures through COMPLETE. */
int dotr_card_text_attach(dotr_card_text_scene_t *scene, unsigned bank);
int dotr_card_popup_pack(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                         unsigned tick, unsigned selection, dotr_card_commands_t *commands);
/* A miss keeps the destination private until direct I/O and verification
 * retire. Retry the same slot and asset or drain before changing requests. */
int dotr_card_text_load(dotr_card_text_scene_t *scene, unsigned slot,
                        const dotr_card_text_asset_t *asset, size_t package_bytes);
int dotr_card_text_cancel(dotr_card_text_scene_t *scene);
/* Call begin after pvr_wait_ready. The caller issues lists and other layers
 * of this scene in order. Text submission covers the no-depth-write UI route.
 * Finish after all lists. Retire releases sampling ownership at COMPLETE.
 * A failed tracked finish holds the resources pending device recovery. */
/* One Graphics-owned destination borrowed by Storage. Keep scene at its
 * address for its lifetime. The generation survives close and reopen. */
typedef struct {
    dotr_card_text_scene_t *owner;
    void *destination;
    size_t bytes;
    uint32_t medium;
    uint64_t generation;
} dotr_card_frame_transfer_t;

int dotr_card_frame_reserve(dotr_card_text_scene_t *scene, uint32_t medium,
                            dotr_card_frame_transfer_t *transfer);
/* Call only after the underlying transport, callbacks and device have
 * relinquished the range (or after a submission which never acquired it).
 * Keep the reservation on pending cancellation or indeterminate retirement. */
int dotr_card_frame_retired(dotr_card_text_scene_t *scene,
                            const dotr_card_frame_transfer_t *transfer,
                            uint32_t current_medium, size_t transferred, int status);

/* On dismount or scene transition, drop the old atlas only after file and
 * render ownership have both retired. This also applies to staged uploads. */
int dotr_card_frame_unload(dotr_card_text_scene_t *scene);

/* Load the verified CARDFRME.PVR bytes once at scene entry. */
int dotr_card_frame_upload(dotr_card_text_scene_t *scene, const void *source, size_t bytes);
/* Submit one complete window in an ordered translucent list with RGB-only
 * destination use. The caller supplies the current Yes/No selection. */
int dotr_card_popup_draw(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                         unsigned tick, unsigned selection);
typedef struct {
    dotr_card_commands_t commands;
    dotr_card_popup_t popup;
    const dotr_card_text_asset_t *asset;
    pvr_ptr_t text_address, atlas_address;
    unsigned bank, selection;
} dotr_card_retained_t;

/* Cache one layer across frames. Zero-initialize, and discard on device
 * shutdown. At a cache hit only one contiguous PVR submission is needed. */
int dotr_card_popup_replay(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup,
                           unsigned tick, unsigned selection, dotr_card_retained_t *retained);
int dotr_card_text_begin(dotr_card_text_scene_t *scene);
int dotr_card_text_draw(const dotr_card_text_scene_t *scene, const dotr_card_popup_t *popup);
int dotr_card_text_finish(dotr_card_text_scene_t *scene, pvr_render_ticket_t *ticket);
int dotr_card_text_retire(dotr_card_text_scene_t *scene);
int dotr_card_text_close(dotr_card_text_scene_t *scene);

#endif
