#ifndef DOTR_GALLERY_BANK_H
#define DOTR_GALLERY_BANK_H

#include "deck_draw.h"
#include "duel_window_media.h"

/* One per retained frame. Zero initialize; never copy a live loan. */
typedef struct {
    dotr_duel_window_media_t *owner;
    dotr_duel_panel_frame_t media;
    dotr_deck_materials_t colors;
    dotr_deck_text_t text;
    union {
        dotr_deck_frame_t deck;
        dotr_trade_prompts_t trade;
    } view;
    unsigned mode;
} dotr_gallery_bank_t;

/* Acquire the view before committing the game's draw clocks. A pending
 * acquisition is retryable. Packet retries use only the frozen bank. */
int dotr_gallery_bank_capture(dotr_gallery_bank_t *bank, unsigned mode,
                              dotr_duel_window_media_t *owner, uint32_t medium,
                              unsigned first_ink);
/* Deck list layer only. Other panes/ghosts precede the cursor. For trade
 * call controls once per side, before its detail fade and ready overlay. */
int dotr_gallery_bank_lists(const dotr_gallery_bank_t *bank, dotr_field_packet_buffer_t *ui);
int dotr_gallery_bank_controls(const dotr_gallery_bank_t *bank, unsigned port,
                               dotr_field_packet_buffer_t *ui);
/* Activate under exclusive palette ownership before submit. Retire an
 * unused capture or a completed bank only after replay is also dropped. */
int dotr_gallery_bank_activate(const dotr_gallery_bank_t *bank);
int dotr_gallery_bank_retire(dotr_gallery_bank_t *bank);

#endif
