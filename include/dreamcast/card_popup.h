#ifndef DOTR_CARD_POPUP_H
#define DOTR_CARD_POPUP_H

#include <stdint.h>

typedef struct {
    uint16_t message;
    int16_t dx, dy;
    uint8_t kind, slot;
} dotr_card_popup_t;

/* The ordinary save's pending status maps to these two message IDs. */
static inline int dotr_card_popup_is_saving(const dotr_card_popup_t *popup) {
    return popup->kind == 20 && (popup->message == 0x9d4 || popup->message == 0x9d5);
}

typedef struct {
    dotr_card_popup_t dialogs[4];
    unsigned count, selection;
} dotr_card_popups_t;

/* Collect the active memory-card dialog slots in authored order. */
int dotr_game_card_popups(dotr_card_popups_t *result);
/* Trade and Custom Duel only use the message slot, not the other duel windows. */
int dotr_game_gallery_popup(dotr_card_popups_t *result);

#endif
