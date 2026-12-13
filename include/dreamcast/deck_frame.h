#ifndef DOTR_DECK_FRAME_H
#define DOTR_DECK_FRAME_H

#include <stdbool.h>
#include <stdint.h>
#include "dreamcast/native_picture.h"

enum { DOTR_DECK_ROWS = 5, DOTR_DECK_GHOSTS = 8 };
typedef struct {
    uint16_t card, message, attack, defense;
    int16_t rank;
    uint8_t kind_icon, attr_icon, level, cost;
    uint8_t copies[4], total;
    int8_t color;
    bool leader, monster, fresh, empty, dim;
} dotr_deck_card_t;

typedef struct {
    dotr_deck_card_t cards[DOTR_DECK_ROWS];
    int16_t x;
    uint16_t first, count;
    uint8_t selected, sort;
    bool visible, secondary;
} dotr_deck_column_t;

typedef struct {
    dotr_deck_card_t card;
    int16_t x, y;
    uint8_t opacity;
} dotr_deck_ghost_t;

typedef struct {
    dotr_deck_column_t columns[2];
    dotr_deck_ghost_t ghosts[DOTR_DECK_GHOSTS];
    dotr_native_picture_t picture;
    uint32_t depth;
    int16_t scroll, detail_card;
    uint16_t deck_cost;
    uint8_t player, deck, deck_count, mode, ghost_count, detail_page;
    bool library, has_picture, show_hints, shortcuts;
} dotr_deck_frame_t;

/* Capture once at the authored draw edge, not on media or packet retries.
 * secondary_sort is the current pad 0 held 0x100 bit. The resulting value
 * owns no pointers into the campaign workspace. */
int dotr_deck_capture(dotr_deck_frame_t *out, bool secondary_sort);
/* Production capture samples the modifier and sort selector with the rows. */
int dotr_deck_capture_live(dotr_deck_frame_t *out);
#endif
