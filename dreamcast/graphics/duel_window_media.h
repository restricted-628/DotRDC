#ifndef DOTR_DUEL_WINDOW_MEDIA_H
#define DOTR_DUEL_WINDOW_MEDIA_H

#include "duel_window_assets.h"
#include "duel_player_panel_draw.h"
#include "duel_hud_io.h"

typedef struct {
    dotr_duel_window_assets_t assets;
    dotr_model_reader_t reader;
    void *staging;
    uint32_t transfer, generation, medium;
    unsigned chunk;
    int failure;
    bool closing, cancel_requested, reader_leased;
    bool with_panels, panel_materials_ready, panel_palettes_active;
    unsigned digit_bank, button_bank;
    pvr_txr_surface_t digits, portraits, guide;
    uint32_t digit_palette[16];
    dotr_duel_panel_materials_t panel_materials;
} dotr_duel_window_media_t;

typedef struct {
    dotr_duel_window_view_t windows;
    const dotr_duel_panel_materials_t *materials;
} dotr_duel_panel_frame_t;

/* Begin and tick on the SzFile owner thread outside SzFile_DoRequestS.
 * The caller passes one admitted medium token and a digest verifier.
 * The ready result publishes the complete texture pair atomically. */
int dotr_duel_window_media_begin(dotr_duel_window_media_t *owner, uint32_t medium, unsigned first_bank);
/* The first practice owner claims the exact original portrait rows before
 * starting I/O. Both window and panel media share one reader and scratch.
 * An unenrolled pair is refused before allocating or opening either file. */
int dotr_duel_window_media_begin_practice(dotr_duel_window_media_t *owner, uint32_t medium,
                                         unsigned first_bank, unsigned digit_bank, unsigned button_bank,
                                         const int16_t portrait_rows[2]);
int dotr_duel_window_media_poll(dotr_duel_window_media_t *owner, uint32_t medium,
                                dotr_model_verify_t verify);
int dotr_duel_window_media_acquire(dotr_duel_window_media_t *owner, uint32_t medium,
                                   dotr_duel_window_view_t *view);
int dotr_duel_window_media_acquire_panels(dotr_duel_window_media_t *owner, uint32_t medium,
                                         dotr_duel_panel_frame_t *frame);
/* Capture once at the game's window draw position and append both panels.
 * Returns 1 with a frame loan and snapshot when visible, or 0 when hidden.
 * Reuse that snapshot and loan for the later command guide and field label.
 * A refusal leaves the span extent, frame loan and snapshot unpublished. */
int dotr_duel_window_media_record_panels(dotr_duel_window_media_t *owner, uint32_t medium,
                                         void *packets, size_t capacity, size_t *written,
                                         dotr_duel_panel_frame_t *frame,
                                         dotr_duel_player_panels_t *capture);
/* Call immediately before issuing the ordered UI list under exclusive
 * ownership of the chosen palette banks. Releases use the same windows
 * generation on owner->assets, after the frame's last render retirement. */
int dotr_duel_window_media_activate_panels(dotr_duel_window_media_t *owner,
                                          const dotr_duel_panel_frame_t *frame);
/* Existing frame loans still activate/release through owner->assets.
 * Removing this owner requires both file and render retirement. */
int dotr_duel_window_media_close(dotr_duel_window_media_t *owner);

#endif
