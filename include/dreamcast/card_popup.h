#ifndef DOTR_CARD_POPUP_H
#define DOTR_CARD_POPUP_H

#include <stdint.h>

typedef struct {
    uint16_t message;
    int16_t dx, dy;
    uint8_t kind, slot;
} dotr_card_popup_t;

typedef struct {
    dotr_card_popup_t dialogs[4];
    unsigned count, selection;
} dotr_card_popups_t;

/* Collect the active memory-card dialog slots in authored order. */
int dotr_game_card_popups(dotr_card_popups_t *result);

#endif
