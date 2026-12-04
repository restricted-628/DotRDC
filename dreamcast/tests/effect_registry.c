#include "common.h"

/* Synthetic initial state, but all slot lookup, retirement and public
 * unit/blackout access goes through the separately compiled real manager. */
static volatile unsigned checks, failures;
static unsigned releases, callbacks;
static void check(int ok) { ++checks; failures += !ok; }
void SzMem_Free(s32 p) { check(p == (s32)(0x4000 + 4 * releases)); ++releases; }
s32 SzDuel_GetUnitModelID(s32 side, s32 unit) { return -1; }
s32 SzModel_InqRefID(s32 id, s32 ref) { return -1; }
s32 SzModel_SetRefID_RefNo(s32 id, s32 ref, s32 index) { return 0; }
static void ended(s32 value) { check(value == 0x327); ++callbacks; }
__attribute__((noinline)) int dotr_registry_result(void) { return failures != 0; }

int main(void) {
    SzEffect_SetFrom(0x209);
    SzEffect_SetTarget(0x105);
    SzEffect_SetBlackOutForMonster(0x81);
    SzEffect_SetBlackOutForDuel(0xa2);
    SzEffect_SetBlackOutForBattle(0xdf);
    check(dotrEffectState.source_unit == 0x209 && SzEffect_GetFrom() == 0x209);
    check(dotrEffectState.target_unit == 0x105 && SzEffect_GetTarget() == 0x105);
    for (unsigned i = 0; i < 32; ++i) {
        dotrEffectState.modules[i][0] = 0xabcd0000 | ((500 + i) << 6) | 2;
        dotrEffectState.modules[i][1] = 0x4000 + i * 4;
    }
    for (unsigned i = 0; i < 24; ++i) {
        u32 *slot = dotrEffectState.slots[i];
        slot[0] = ((500 + i) << 19) | ((8000 + i) << 3) | 1;
        slot[4] = 0xabcdef00 + i;
        check(SzEffect_IsUse(i) == 1);
        check(SzEffect_IsUse2(0, 500 + i) == 1);
        check(SzEffect_GetCount(i) == 8000 + (int)i);
        check((u32)SzEffect_GetStatus(i) == slot[4]);
        check(SzEffect_GetModuleInfo(0, 500 + i) == (u8 *)dotrEffectState.modules[i]);
    }
    SzEffect_TrimModule();
    for (unsigned i = 0; i < 32; ++i)
        check((dotrEffectState.modules[i][0] & 7) == (i < 24 ? 2u : 3u));
    check(SzEffect_Sleep2(0, 523, 1) == 1);
    check((dotrEffectState.slots[23][0] >> 29) == 1);
    check((dotrEffectState.slots[22][0] >> 29) == 0);
    dotrEffectState.slots[23][2] = (u32)ended;
    dotrEffectState.slots[23][3] = 0x327;
    check(SzEffect_Destroy(23) == 1);
    check(callbacks == 1 && SzEffect_IsUse(23) == 0);
    check((dotrEffectState.modules[23][0] & 7) == 3);
    SzEffect_Clear();
    check(releases == 32 && callbacks == 1);
    for (unsigned i = 0; i < 32; ++i) {
        check(dotrEffectState.modules[i][0] == (0xabcd0000u | ((500 + i) << 6)));
        check(dotrEffectState.modules[i][1] == 0);
    }
    for (unsigned i = 0; i < 24; ++i) {
        check(!SzEffect_IsUse(i));
        check(SzEffect_GetCount(i) == 8000 + (int)i);
        check((u32)SzEffect_GetStatus(i) == 0xabcdef00 + i);
    }
    check(dotrEffectState.loaded_group == -1 && dotrEffectState.loaded_card == -1);
    check(!SzEffect_GetFrom() && !SzEffect_GetTarget());
    check(SzEffect_GetBlackOutForMonster() == 0x81);
    check(SzEffect_GetBlackOutForDuel() == 0xa2);
    check(SzEffect_GetBlackOutForBattle() == 0xdf);
    SzEffect_Clear();
    check(releases == 32);
    return dotr_registry_result();
}
