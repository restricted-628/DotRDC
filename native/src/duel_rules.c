#include "duel_rules.h"
/* Do_CheckLandAgreement. These are monster-type masks. Toon uses the
 * authored equip/Toon bit for each card rather than the monster type. */
int duel_terrain_bonus(unsigned card, unsigned field) {
    const CardConstInfo *info = SzDuel_GetCardConstInfo(card);
    if (!info || card >= 683 || info->kind >> 5 || field >= 10) return 0;
    if (field == 6) return (duel_equip_matches[card][6] & 2) ? 500 : -500;
    static const uint32_t bonuses[10] = {
        [0] = (1u<<4)|(1u<<5)|(1u<<9)|(1u<<17)|(1u<<19),
        [1] = (1u<<2)|(1u<<10)|(1u<<14)|(1u<<18),
        [2] = (1u<<0)|(1u<<6)|(1u<<8)|(1u<<15),
        [3] = (1u<<3)|(1u<<4),
        [4] = (1u<<12)|(1u<<13)|(1u<<15)|(1u<<16),
        [5] = (1u<<1)|(1u<<2)|(1u<<7),
        [9] = 1u<<20,
    };
    static const uint32_t penalties[10] = {
        [0] = 1u<<7,
        [1] = (1u<<19)|(1u<<12)|(1u<<13)|(1u<<16),
        [2] = 1u<<2,
        [3] = 1u<<1,
        [4] = (1u<<14)|(1u<<17),
        [5] = 1u<<8,
    };
    unsigned kind = 1u << (info->kind & 31);
    if (bonuses[field] & kind) return 500;
    if (penalties[field] & kind) return -500;
    return 0;
}

unsigned duel_field_stat(unsigned base, int bonus) {
    int adjusted = (int)base + bonus;
    if (adjusted <= 0) return 0;
    return adjusted < 9999 ? (unsigned)adjusted : 9999;
}

duel_battle_result_t duel_battle_compare_modified(unsigned attacker,unsigned defender,bool defense,bool leader,
 unsigned attacker_curse,unsigned defender_curse,unsigned field,int attack_mod,int defense_mod) {
 const CardConstInfo *a=SzDuel_GetCardConstInfo(attacker),*d=SzDuel_GetCardConstInfo(defender);
 assert(a&&d&&(a->kind>>5)==0&&(d->kind>>5)==0);
 duel_battle_result_t r={.attack=a->apWithFlags&8191,.defend=(defense?d->dpWithFlags:d->apWithFlags)&8191,.leader=leader,.defense=defense};
 r.attack=duel_field_stat(r.attack,duel_terrain_bonus(attacker,field)+attack_mod);
 if(!leader)r.defend=duel_field_stat(r.defend,duel_terrain_bonus(defender,field)+defense_mod);
 if(leader) {r.damage=r.attack;r.damage_side=1;return r;}
 int advantage=ChkAttrAdv(a->lvAttr&15,d->lvAttr&15);
 /* Attribute advantage spellbinds the survivor for one turn; it does not
  * add an invented ATK bonus or override the numerical battle outcome. */
 r.bind_attack=advantage<0&&!attacker_curse;r.bind_defend=advantage>0&&!defender_curse;
 if(defense) {
  if(r.attack>r.defend)r.destroy_defend=true;
  else if(r.attack<r.defend) {r.damage=r.defend-r.attack;r.damage_side=0;}
 } else if(r.attack>r.defend) {r.destroy_defend=true;r.damage=r.attack-r.defend;r.damage_side=1;}
 else if(r.attack<r.defend) {r.destroy_attack=true;r.damage=r.defend-r.attack;r.damage_side=0;}
 else r.destroy_attack=r.destroy_defend=true;
 return r;
}

duel_battle_result_t duel_battle_compare_on_field(unsigned attacker,unsigned defender,bool defense,bool leader,unsigned attacker_curse,unsigned defender_curse,unsigned field) {
 return duel_battle_compare_modified(attacker,defender,defense,leader,attacker_curse,defender_curse,field,0,0);
}

duel_battle_result_t duel_battle_compare(unsigned attacker,unsigned defender,bool defense,bool leader,unsigned attacker_curse,unsigned defender_curse) {
    return duel_battle_compare_on_field(attacker,defender,defense,leader,attacker_curse,defender_curse,7);
}

/* Card-detail predicates: TaEnc_GetEnchantLst and the rank-controlled
 * ability page (SzDuel_GetUnitLeaderAbility3 with ignoreOption=1). */
unsigned duel_card_enchants(unsigned card,u16 result[12]) {
 if(card>=683)return 0;
 unsigned count=0;
 for(unsigned bit=0;bit<49&&count<12;++bit) {
  unsigned equip=752+bit;
  if(equip==789||equip==780||equip==796)continue;
  if(duel_equip_matches[card][bit/8]&(1u<<(bit%8)))result[count++]=equip;
 }
 return count;
}
bool duel_card_leader_ability(unsigned card,unsigned side,unsigned ability) {
 if(card>=683||card==671||side>1||ability>16)return false;
 unsigned value=duel_leader_effects[card][ability^1];
 if(value==65535)return false;
 if(ability<2)return value!=0;
 unsigned rank=(ability==7||ability==8||ability==10||ability==14)?value&255:value>>8;
 return SzData_GetRank(side,card)>=(s32)rank;
}
