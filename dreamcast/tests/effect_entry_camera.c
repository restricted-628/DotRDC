#include "common.h"
#include "dreamcast/effect_entry.h"

extern s32 dotr_play_c000(void *, s32);
extern s32 dotr_play_b737(void *, s32);
extern s32 dotr_play_c572(void *, s32);
static _Alignas(16) u8 unit_data[0x100];
static Vec4f card, model;
static unsigned starts;
static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures += !ok; }

/* Stand-ins for board selection, coordinates and model storage.
 * No order table or renderer is linked into the entry test. */
void *SzDuel_GetCardInfo(s32 side, s32 index) {
    check(side == 2 && index == 10); return unit_data;
}
s32 SzDuel_GetUnit(s32 side, s32 index) { return (s32)SzDuel_GetCardInfo(side, index); }
s32 SzDuel_GetUnitModelID(s32 side, s32 index) {
    check(side == 2 && index == 10); return 17;
}
s32 SzModel_IsModelDisp(s32 index) { check(index == 17); return 1; }
s32 SzModel_GetPos(s32 index, void *out) { check(index == 17); *(Vec4f *)out=model; return 1; }
s32 SzModel_SetPos(s32 index, void *src) { check(index == 17); model=*(Vec4f *)src; return 1; }
void SzDuel_CalcUnitPos(s32 x, s32 z, s32 height, void *out) {
    check(x == 7 && z == 5 && height == 0); ++starts; *(Vec4f *)out=(Vec4f){60,90,-30,1};
}
__attribute__((noinline)) int dotr_entry_result(void) { return failures != 0; }

/* Check visible simulation state, not private offsets in the overlay. */
int gravity_at_tick(int tick) {
    int k=tick<30?tick:30;
    return model.x==2*k && model.y==20+k && model.z==-k && model.w==7 &&
           card.x==2*k && card.y==3*k && card.z==-k && card.w==-2 &&
           !!(unit_data[0x57]&128)==(tick<32) && !!(unit_data[0x58]&1)==(tick<32);
}

int main(void) {
    struct { u32 guard0[4]; u32 work[24]; u32 guard1[4]; } w = {{77}, {99}, {88}};
    *(Vec4f **)(unit_data+4)=&card;
    unit_data[0x45]=10; unit_data[0x46]=17;
    model.y=20; model.w=7; card.w=-2;
    SzEffect_SetFrom(0x100); SzEffect_SetTarget(0x20a);
    DotrEffectEntry finish = dotr_find_named_effect(0, 0);
    DotrEffectEntry battle_finish = dotr_find_named_effect(1, 737);
    DotrEffectEntry move = dotr_find_named_effect(0, 572);
    check(finish == dotr_play_c000 && move == dotr_play_c572 && finish != move);
    check(battle_finish == dotr_play_b737 && battle_finish != finish);
    check(!dotr_find_named_effect(-1, 0) && !dotr_find_named_effect(0, -1));
    check(!dotr_find_named_effect(0, 573) && !dotr_find_named_effect(0, 571));
    check(!dotr_find_named_effect(1, 0) && !dotr_find_named_effect(2, 0));
    for (int code = -3; code <= 0; ++code) {
        check(finish(w.work, code) == 8 && battle_finish(w.work, code) == 8);
        for (unsigned j = 0; j < 24; ++j)
            check(w.work[j] == (j ? 0 : 99));
    }
    check(move(w.work, 0x507) == 0 && starts == 1);
    check((unit_data[0x57]&128) && (unit_data[0x58]&1));
    for (int i=1; i<=32; ++i) {
        check(move(w.work, -1) == (i==32 ? 8 : 0));
        check(gravity_at_tick(i));
    }
    check(!(unit_data[0x57]&128) && !(unit_data[0x58]&1));
    check(w.guard0[0] == 77 && w.guard1[0] == 88 && starts == 1);
#ifdef DOTR_TEST_MANAGER
    extern unsigned run_manager_io(void);
    card=(Vec4f){0,0,0,-2}; model=(Vec4f){0,20,0,7};
    failures += run_manager_io();
    check(starts==2 && model.x==60 && model.y==50 &&
          model.z==-30 && model.w==7 && card.y==90 && card.w==-2);
#endif
#ifdef DOTR_TEST_REAL_DISC
    extern int printf(const char *,...);
    printf("DOTR real-disc %s checks=%u failures=%u\n", failures?"FAIL":"PASS",checks,failures);
#endif
    return dotr_entry_result();
}
