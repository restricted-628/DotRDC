#ifndef DOTR_DUEL_SETUP_H
#define DOTR_DUEL_SETUP_H

#include <stdbool.h>
#include <stdint.h>

/* Both custom previews and the editor use the same ten terrain rows.
 * The middle of five choices is selected. Map keys are owner:index,
 * with owner 2 for the 24 built-in boards. No save pointers escape. */
typedef struct {
    uint8_t field[49], count[10], width[10];
} dotr_terrain_grid_t;

typedef struct {
    uint8_t cursor, menu, deck, charge, pending_charge;
    uint8_t duelist, active_deck;
    uint16_t name_message, leader, cost;
    uint16_t leader_message;
    int16_t portraits[3]; /* deck index, -1 for an empty slot */
    uint8_t kind, playable;
    bool can_edit;
    int16_t rank;
    uint16_t life, pending_life;
    bool leader_ability, pending_ability, show_cards, pending_cards;
} dotr_setup_player_t;

typedef struct {
    dotr_setup_player_t players[2];
    uint8_t opponent;
    uint8_t items[2][5];
    bool choose_map, edit_map, exit, yes;
    uint16_t choices[5];
    dotr_terrain_grid_t preview;
} dotr_custom_frame_t;

typedef struct {
    dotr_terrain_grid_t grid;
    uint8_t x, y, selected, icon_pulse;
    uint8_t highlight_bgra[49][4];
} dotr_editor_frame_t;

int dotr_custom_capture(dotr_custom_frame_t *out);
/* Updates the original pulse once. Reuse the snapshot on redraw. */
int dotr_editor_capture(dotr_editor_frame_t *out);

#endif
