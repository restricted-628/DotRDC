/* Inside the resident effect manager's single zero-initialized allocation.
 * The records have multiple packed views in the recovered game code. */
#ifndef DOTR_EFFECT_STATE_H
#define DOTR_EFFECT_STATE_H
typedef struct {
    u32 modules[32][2];
    u32 slots[24][6];
    s32 loaded_group, loaded_card;
    s32 target_unit, source_unit;
    u8 monster_blackout;
    s8 duel_blackout, battle_blackout;
    u8 reserved;
} DotrEffectState;
_Static_assert(sizeof(DotrEffectState) == 0x354 &&
               __builtin_offsetof(DotrEffectState, slots) == 0x100 &&
               __builtin_offsetof(DotrEffectState, loaded_group) == 0x340 &&
               __builtin_offsetof(DotrEffectState, target_unit) == 0x348 &&
               __builtin_offsetof(DotrEffectState, monster_blackout) == 0x350,
               "effect state and interior game labels");
extern DotrEffectState dotrEffectState;
#define effectSource (dotrEffectState.source_unit)
#define effectTarget (dotrEffectState.target_unit)
#define MonsterBlackOutEffect (dotrEffectState.monster_blackout)
#define blackOutForDuel (dotrEffectState.duel_blackout)
#define blackOutForBattle (dotrEffectState.battle_blackout)
#endif
