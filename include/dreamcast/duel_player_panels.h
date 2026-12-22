#ifndef DOTR_GAME_DUEL_PLAYER_PANELS_H
#define DOTR_GAME_DUEL_PLAYER_PANELS_H

#include <stdbool.h>
#include <stdint.h>
#include "duel_card_info.h"

typedef struct {
    uint16_t life_points;
    int16_t portrait_row;
    uint8_t power, deck, monsters, spells;
    bool human, reveal_counts;
} dotr_duel_player_panel_t;

enum { DOTR_DUEL_HAND_CAPACITY = 5 };
typedef struct {
    int32_t x, y;
    uint8_t pick_order;
    bool selected;
} dotr_duel_hand_mark_t;

typedef struct {
    dotr_duel_player_panel_t panels[2];
    dotr_duel_hand_mark_t hand_marks[DOTR_DUEL_HAND_CAPACITY];
    uint8_t side, slide, field_kind, hand_mark_count;
    int8_t guide_variant;
    dotr_duel_window_detail_t detail;
} dotr_duel_player_panels_t;

/* Read the same two PICMINI selectors as SzText_LoadMerge(5/6) without
 * advancing the HUD. The practice entry uses these before claiming I/O. */
void dotr_duel_player_panel_portraits(int16_t rows[2]);

/* True only when the original mode draw would call SzDuel_DrawWindow. */
bool dotr_duel_player_panels_mode_draw(void);

/* In the live mode-1 draw, call once in place of the window preamble.
 * Advances the authored window slide by one draw, including the hidden
 * side/turn latch. Returns 1 when the panels draw, 0 when hidden or busy.
 * Replaying a submitted bank uses the existing snapshot. */
int dotr_duel_capture_player_panels(dotr_duel_player_panels_t *out);

#endif
