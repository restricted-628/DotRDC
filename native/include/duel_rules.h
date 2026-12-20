#ifndef DOTR_DUEL_RULES_H
#define DOTR_DUEL_RULES_H
#include "duel_core.h"
/* Ordinary monster battle, with field/effect/leader admission performed by the
 * caller. Values follow Battle(0x246810), not the paper card game's rules. */
typedef struct {
 unsigned attack,defend,damage,damage_side;
 bool destroy_attack,destroy_defend,bind_attack,bind_defend,leader,defense;
} duel_battle_result_t;
duel_battle_result_t duel_battle_compare(unsigned attacker,unsigned defender,bool defense,bool leader,unsigned attacker_curse,unsigned defender_curse);
int duel_terrain_bonus(unsigned card, unsigned field);
unsigned duel_field_stat(unsigned base, int bonus);
duel_battle_result_t duel_battle_compare_on_field(unsigned attacker,unsigned defender,bool defense,
    bool leader,unsigned attacker_curse,unsigned defender_curse,unsigned field);
duel_battle_result_t duel_battle_compare_modified(unsigned attacker,unsigned defender,bool defense,bool leader,
    unsigned attacker_curse,unsigned defender_curse,unsigned field,int attack_mod,int defense_mod);
s32 ChkAttrAdv(s32 first,s32 second);
extern const u32 duel_monster_effects[683][5][2];
extern const u16 duel_leader_effects[683][20];
extern const u8 duel_equip_matches[683][7];
typedef struct {u16 kind,score;} duel_equip_rule_t;
extern const duel_equip_rule_t duel_equip_rules[49];
extern const u32 dotr_lesson_circle_param;
extern const u16 dotr_lesson_ritual_result;
unsigned duel_card_enchants(unsigned card,u16 result[12]);
bool duel_card_leader_ability(unsigned card,unsigned side,unsigned ability);
#endif
