#ifndef DOTR_DUEL_CORE_H
#define DOTR_DUEL_CORE_H
#include "duel_api.h"

enum {
    DUEL_BOARD_CELLS = 49,
    DUEL_RETAIL_MAPS = 46,
    DUEL_PROFILE_MAPS = 5,
    DUEL_MAP_COUNT = DUEL_RETAIL_MAPS + 2 * DUEL_PROFILE_MAPS,
};

typedef struct {
    u8 terrain[DUEL_BOARD_CELLS];
    u16 leader[2];
    u16 deck[2][40];
    u8 player[2];
    bool shuffle[2];
    u8 first_side;
    u8 stage;
    u16 life[2];
    u8 summon_charge[2];
} duel_setup_t;

bool duel_read_map(unsigned stage, u8 terrain[DUEL_BOARD_CELLS]);
bool duel_setup_profiles(duel_setup_t *setup, unsigned stage, unsigned first_side,
                         const unsigned player_modes[2], const u16 life[2],
                         const u8 summon_charge[2]);
bool duel_core_start(const duel_setup_t *setup);
bool duel_setup_practice(duel_setup_t *setup, unsigned lesson);
bool duel_draw_hand(unsigned side, unsigned leader);
int duel_core_selftest(void);
#endif
