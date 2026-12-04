#ifndef DOTR_DUEL_CARD_INFO_H
#define DOTR_DUEL_CARD_INFO_H

#include <stdbool.h>
#include <stdint.h>

enum { DOTR_DUEL_CARD_INFO_COUNT = 2, DOTR_DUEL_BIND_INFINITE = 255 };

typedef enum {
    DOTR_DUEL_INFO_EMPTY,
    DOTR_DUEL_INFO_HIDDEN,
    DOTR_DUEL_INFO_CARD,
    DOTR_DUEL_INFO_MONSTER,
    DOTR_DUEL_INFO_LEADER,
} dotr_duel_card_info_kind_t;

/* Pointer-free draw input. The coordinates and frame describe the original
 * window requests. Hidden cards carry only the placeholder messages and
 * the visible bind and badge-pulse state. */
typedef struct {
    int16_t top, name_message, type_message, rank_message, rank;
    uint16_t attack, defense, leader_abilities;
    uint8_t side, frame_style, kind, type_icon, attribute, land_effect, bind;
    int8_t advantage;
    bool highlight, monster_effect, extended_range, summon_icon, summon_ready;
} dotr_duel_card_info_t;

typedef struct {
    dotr_duel_card_info_t card_info[DOTR_DUEL_CARD_INFO_COUNT];
    float controller_cos, controller_sin;
    int16_t turn_remaining, controller_y, cost_y;
    int16_t level, summon_cost;
    uint8_t count, controller_alpha, cost_side, badge_alpha;
    bool controller_visible, cost_visible, cost_hidden;
} dotr_duel_window_detail_t;

#endif
