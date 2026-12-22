#ifndef DOTR_GALLERY_BANK_H
#define DOTR_GALLERY_BANK_H

#include "deck_draw.h"
#include "duel_window_media.h"

/* One zero-initialized cache per gallery owner. Each live, distinct page
 * uses 320 x (64,128,256,512) RGB565 according to the unique visible rows.
 * Mode 6 owns the X32 sampling pitch for its letterboxed UI submission.
 * No VRAM is reserved up front; a miss never evicts a live page. */
typedef struct {
    pvr_txr_surface_t target;
    pvr_render_ticket_t ticket;
    pvr_poly_hdr_t header;
    const dotr_duel_window_media_t *owner;
    dotr_deck_card_t cards[DOTR_DECK_GHOSTS];
    unsigned refs, count, deck, state;
    int failure;
} dotr_gallery_page_t;

typedef struct {
    dotr_gallery_page_t pages[DOTR_DUEL_WINDOWS_FRAMES];
} dotr_gallery_flight_cache_t;

/* One per retained frame. Zero initialize; never copy a live loan. */
typedef struct {
    dotr_duel_window_media_t *owner;
    dotr_duel_panel_frame_t media;
    /* Optional independently pinned PICMINI pair for this captured deck. */
    const dotr_duel_panel_materials_t *leader;
    dotr_deck_materials_t colors;
    dotr_deck_text_t text;
    dotr_deck_art_t art;
    dotr_gallery_page_t *page;
    uint8_t tile[DOTR_DECK_GHOSTS];
    union {
        dotr_deck_frame_t deck;
        struct {
            dotr_trade_frame_t trade;
            dotr_deck_frame_t panes[2];
        };
        dotr_custom_frame_t custom;
        dotr_editor_frame_t editor;
    } view;
    unsigned mode;
} dotr_gallery_bank_t;

/* Acquire the view before committing the game's draw clocks. A pending
 * acquisition is retryable. Missing visible leader art returns -ENOENT
 * without consuming a tick. Packet retries use only the frozen bank. */
int dotr_gallery_bank_capture(dotr_gallery_bank_t *bank, unsigned mode,
                              dotr_duel_window_media_t *owner, uint32_t medium,
                              unsigned first_ink);
/* Freeze the requested leader before the indexed texture read. Composition
 * still refuses an absent visible row. Never replay the game draw on a miss. */
int dotr_gallery_bank_freeze_deck(dotr_gallery_bank_t *bank,
                                  dotr_duel_window_media_t *owner,uint32_t medium);
/* Supply one idle four-slot cache per retained bank, opened once per scene.
 * Poll after capture with the same verified row catalogue and cache. */
int dotr_gallery_bank_prepare_art(dotr_gallery_bank_t *bank,const uint32_t *checksums,
                                  dotr_picture_frame_t *cache);
/* Deck title, library, detail and lists. Ghosts precede cursor/dialogs. For trade
 * call controls once per side, before its detail fade and ready overlay. */
int dotr_gallery_bank_lists(const dotr_gallery_bank_t *bank, dotr_field_packet_buffer_t *ui);
int dotr_trade_append(const dotr_gallery_bank_t *bank,dotr_field_packet_buffer_t *ui);
/* Publish only a complete Deck Edit or Trade frame, in authored layer order. */
int dotr_gallery_bank_compose(const dotr_gallery_bank_t *bank,dotr_field_packet_buffer_t *ui);
/* Append just the Custom Duel chooser or the Map Edit HUD. The surrounding
 * player panels and 3D stage are separate layers. */
int dotr_gallery_bank_map(const dotr_gallery_bank_t *bank,dotr_field_packet_buffer_t *ui);
/* Before beginning display, after preceding palette readers complete. Only
 * a miss needs aligned one-row scratch. Poll the same bank on -EAGAIN.
 * Scratch can be reused on return. Append after detail and before controls. */
enum { DOTR_GALLERY_FLIGHT_ROW_BYTES=32768 };
int dotr_gallery_bank_prepare_ghosts(dotr_gallery_bank_t *bank, dotr_gallery_flight_cache_t *cache,
                                     void *scratch, size_t capacity);
int dotr_gallery_bank_ghosts(const dotr_gallery_bank_t *bank, dotr_field_packet_buffer_t *ui);
int dotr_gallery_bank_controls(const dotr_gallery_bank_t *bank, unsigned port,
                               dotr_field_packet_buffer_t *ui);
/* Activate under exclusive palette ownership before submit. Retire an
 * unused capture or a completed bank only after replay is also dropped.
 * A pending RTT returns -EAGAIN. An unverified ticket keeps its resources
 * pinned; do not reset a live bank/cache after an error. */
int dotr_gallery_bank_activate(const dotr_gallery_bank_t *bank);
int dotr_gallery_bank_retire(dotr_gallery_bank_t *bank);

#endif
