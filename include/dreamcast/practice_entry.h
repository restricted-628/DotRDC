#ifndef DOTR_PRACTICE_ENTRY_H
#define DOTR_PRACTICE_ENTRY_H

#include "deck_frame.h"

/* Called after the authored transition reaches black and before mode setup. */
int dotr_first_practice_enter(void);
int dotr_first_practice_leave(void);

/* Mode-1 after-draw state. Alpha is the original GS 0..128 rate. */
typedef enum {
    DOTR_PRACTICE_NO_DIALOG,
    DOTR_PRACTICE_TUTORIAL,
    DOTR_PRACTICE_CARD_NAME,
    DOTR_PRACTICE_NOTICE,
} dotr_practice_dialog_t;
typedef struct {
    uint16_t message, rank;
    int16_t y;
    int16_t portrait;
    uint8_t prompt;
    dotr_native_picture_t picture;
    uint8_t type, side, selection, flags;
    uint8_t players[2], cursor, count;
    struct { uint16_t message; uint8_t icon; } rows[5];
    bool active;
} dotr_duel_modal_t;

/* No borrowed graveyard, selected-unit or inventory pointers survive capture. */
typedef struct {
    unsigned fade, message, brightness;
    int x, y;
    dotr_practice_dialog_t dialog;
    int hand_x, hand_y;
    unsigned hand_angle;
    unsigned hand_visible;
    dotr_duel_modal_t modal;
    uint8_t notice, selection;
    bool detail_visible;
    dotr_deck_frame_t detail;
} dotr_practice_after_t;
int dotr_duel_detail_capture(dotr_deck_frame_t *detail, unsigned card, unsigned side);
int dotr_map_popup_capture(dotr_duel_modal_t *modal);
int dotr_first_practice_after(dotr_practice_after_t *frame);

#endif
