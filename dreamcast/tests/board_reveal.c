/* Real game unit lookup, flip, standby, Preset and load walk. Replace
 * the media endpoint and delay publication until the test calls ready(). */
#include "common.h"
#include "tutorial/model_wait.h"
#include "dreamcast/practice_model_groups.h"
#include "dreamcast/practice_actor_game_bridge.h"
#include <errno.h>

Obj_0031ABB0 *modelSlots[84];
Unit duelUnits[3][11];
static _Alignas(32) u8 models[32][0x210];
static int active = 1;
static unsigned loaded;
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x)) { ++failures; if(!first) first=__LINE__; } } while(0)

int test_active(void) { return active; }
bool dotr_practice_actor_game_owns(int slot) { return !!(loaded & (1u << slot)); }
int dotr_practice_actor_game_status(int slot) { return SzModel_IsModelDisp(slot) ? 0 : -EAGAIN; }
s32 SzDuel_Xax2New(s32 number) { return number; }
s32 SzFile_DoRequestS(void) { CHECK(0); return 0; }
s32 test_free(s32 slot) { loaded &= ~(1u << slot); return 1; }
s32 test_load(s32 slot, s32 kind, s32 number, s32 packed) {
    CHECK(slot >= 20 && slot <= 31 && kind == -1 && number == -1 && packed);
    CHECK(!dotr_practice_actor_game_owns(slot));
    models[slot][0x20c] &= ~4;
    loaded |= 1u << slot;
    return 1;
}
static void ready(int slot) {
    CHECK(dotr_practice_actor_game_owns(slot));
    models[slot][0x1f2] = slot;
    models[slot][0x20c] |= 2;
}
static void place(int side, int id) {
    const int slot = id ? 19 + side*5 + id : 30 + side;
    duelUnits[side][id] = (Unit){.team=side, .slot=id, .modelId=slot, .ctlGoalM=128};
    modelSlots[slot] = (void *)models[slot];
    CHECK(SzModel_Preset(slot, id ? 4 : 5, 156));
}

__attribute__((noinline)) void reveal_result(void) { __asm__ volatile(""); }
int main(void) {
    const unsigned leaders = 3u << 30;
    for(int side=0; side<2; ++side)
        for(int i=0; i<=5; ++i) place(side,i);
    for(int i=1; i<=5; ++i)
        CHECK(!SzEffect_IsModelStandby2(i)); /* camera probes are passive */
    lMain_LoadModel();
    CHECK(loaded == leaders);
    for(int i=1; i<=5; ++i) {
        CHECK(SzDuel_SetUnitStatus(0,i,4,1));
        lMain_LoadModel();
        CHECK(loaded == (leaders | (((1u<<i)-1)<<20)));
        CHECK(!SzEffect_IsModelStandby2(i));
        ready(19+i);
        CHECK(SzEffect_IsModelStandby2(i));
    }
    /* Three simultaneous reveals, one explicit standby before flipping. */
    const unsigned player = loaded;
    CHECK(!tutorial_model_ready(0x101));
    CHECK(loaded == player);
    CHECK(SzDuel_SetUnitStatus(1,2,2,1));
    CHECK(SzDuel_SetUnitOpenRate(1,3,1,0));
    CHECK(SzDuel_SetUnitCtlRateM(1,4,1,64));
    lMain_LoadModel();
    CHECK(loaded == (player | (15u << 25)));
    ready(25);
    CHECK(tutorial_model_ready(0x101));
    /* A battle can need a still-hidden defender. */
    CHECK(dotr_szmodel_battle_actor_ready(29,155)==-ESTALE);
    lMain_LoadModel();
    CHECK(!dotr_practice_actor_game_owns(29));
    CHECK(dotr_szmodel_battle_actor_ready(29,156)==-EAGAIN);
    lMain_LoadModel();
    CHECK(loaded == (4095u << 20));
    /* Book again, cancel before servicing, then reuse the same slot. */
    place(1,5);
    CHECK(!tutorial_model_ready(0x105));
    CHECK(SzModel_Preset(29,-1,999));
    duelUnits[1][5].slot=11;
    lMain_LoadModel();
    place(1,5);
    lMain_LoadModel();
    CHECK(!dotr_practice_actor_game_owns(29));
    /* A five-unit barrier should not defer requests 2..5 behind unit 1. */
    for(int i=1;i<=5;i++) place(1,i);
    CHECK(!(tutorial_model_ready(0x101) TUTORIAL_WAIT_AND tutorial_model_ready(0x102)
            TUTORIAL_WAIT_AND tutorial_model_ready(0x103) TUTORIAL_WAIT_AND tutorial_model_ready(0x104)
            TUTORIAL_WAIT_AND tutorial_model_ready(0x105)));
    lMain_LoadModel();
    CHECK(loaded == (4095u << 20));
    place(1,5);
    active=0;
    lMain_LoadModel();
    CHECK(dotr_practice_actor_game_owns(29));
    reveal_result();
    return !!failures;
}
