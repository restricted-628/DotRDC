#ifndef DOTR_DUEL_UI_H
#define DOTR_DUEL_UI_H
#include "tutorial.h"
#include <stdbool.h>
typedef struct {unsigned lp,power,deck,hand,grave,monsters,spells,leader;bool human,hide_counts;} duel_ui_player_t;
typedef struct {
 unsigned card,side,rank,attack,defense,bind,terrain_grade,move_range,leader_abilities;
 bool hidden,leader,monster_effect,summon_ready,destiny_ready;
} duel_ui_banner_t;
typedef struct {
 duel_ui_player_t players[2];unsigned side,turn,card,card_side,field,x,z,bind,flags;
 unsigned rank,attack,defense,level,summon_cost,hud_offset;int command_guide;
 bool hidden,in_hand,leader; tutorial_control_t phase;
 duel_ui_banner_t banner,comparison;
 unsigned comparison_slide;
} duel_ui_state_t;
duel_ui_state_t duel_ui_state(void);
duel_ui_state_t duel_ui_presented_state(void);
int duel_ui_selftest(void);
#endif
