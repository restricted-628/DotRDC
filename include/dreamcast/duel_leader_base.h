#ifndef DOTR_DUEL_LEADER_BASE_H
#define DOTR_DUEL_LEADER_BASE_H

#include "duel_card_draw.h"

enum { DOTR_DUEL_LEADER_BASES = 3 };

typedef struct {
    float corners[4][3];
    uint8_t outline_rgb[3], intensity, opacity, side;
    bool outline;
} dotr_duel_leader_base_t;

typedef struct {
    dotr_duel_leader_base_t bases[DOTR_DUEL_LEADER_BASES];
    dotr_duel_card_draw_t selected;
    uint8_t count;
} dotr_duel_leader_layer_t;

/* Same world pose, visibility and source modulation as the legacy base.
 * Return 1 with one base, 0 when hidden, or negative errno. */
int dotr_duel_capture_leader_base(unsigned side, const float position[3], uint8_t alpha,
                                 bool outline, dotr_duel_leader_base_t *out);

/* Capture the two original bases followed by the selected base or the
 * selected card, in their authored board-card layer after requests. */
int dotr_duel_capture_leader_layer(dotr_duel_leader_layer_t *out);

#endif
