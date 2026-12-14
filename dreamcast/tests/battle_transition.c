/* Exercise the actual duel reservation owner with delayed renderer endpoints. */
#include "common.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/practice_mode.h"
#include "dreamcast/practice_model_groups.h"
#include "dreamcast/duel_unit_draw.h"
#include <errno.h>

volatile unsigned cases, failures;
static int published = -1, entering, leaving, closing;
static unsigned enters, leaves, closes, retired, loads, effects, battle_effects;
u8 gSzDuel_CardConstInfo[20] = {1};

static void check(int ok) { ++cases; if (!ok) ++failures; }
__attribute__((noinline)) void battle_result(void) { __asm__ volatile ("nop"); }
void dotr_native_unsupported(const char *why) {
    (void)why;
    ++failures;
    battle_result();
    for (;;) {}
}

int dotr_szmodel_practice_actor_hooks(void) { return 1; }
int dotr_szmodel_battle_stage(void) { return published; }
int dotr_szmodel_prepare_practice_groups(const int pair[2]) {
    check(pair[0] == 1 && pair[1] == 101);
    return 0;
}
void dotr_szmodel_retire_practice_groups(void) {
    check(published < 0 && closes > retired);
    ++retired;
}
s32 SzData_GetCurrentDeck(s32 side) { return side; }
s32 SzData_GetLeader(s32 side, s32 deck) { check(side == deck); return 0; }
s32 SzEffect_LoadModule(s32 kind, s32 card, s32 mode, void *data) {
    check(!kind && (card == 620 || card == 621) && !mode && !data);
    if (card == 621) ++battle_effects;
    else ++effects;
    return 1;
}
s32 SzModel_LoadMerge(s32 group, s32 set, s32 force) { ++loads; return 1; }
s32 SzModel_Load(s32 slot, s32 kind, s32 number, s32 packed) { ++loads; return 1; }

static int ready(void) { return 0; }
static int begin(const int pair[2]) { return dotr_szmodel_prepare_practice_groups(pair); }
static int close_board(void) { check(published < 0); ++closes; return closing; }
#ifdef DOTR_TEST_BATTLE_ROOM
extern int room_enter_tick(unsigned stage, int wait);
extern int room_leave_tick(int wait);
static int with_room;
#endif
static int enter(unsigned stage) {
    ++enters;
    check(stage < 10);
#ifdef DOTR_TEST_BATTLE_ROOM
    if(with_room) {
        int status = room_enter_tick(stage, entering);
        if(!status) published = stage;
        return status;
    }
#endif
    return entering;
}
static int leave(void) {
    ++leaves;
#ifdef DOTR_TEST_BATTLE_ROOM
    if(with_room) {
        int status = room_leave_tick(leaving);
        if(!status) published = -1;
        return status;
    }
#endif
    return leaving;
}

/* Real SzDuel_Act, SetupDuel and GetField. Observe the calls on each
 * side of the fade, holding the normal file wait after each transition. */
DuelStateBytes duelState;
MapInfo boardSquares[7][7];
u8 D_003181E4, Player_GameState;
static unsigned starts, units, music, returns, results, com, locks;
static int terrain;
static int waiting;
static Unit fighters[2];
u32 D_002914E0, D_002914E8, D_002914F0;
_Alignas(16) s32 D_00291500[4];
u16 D_00318116;
s64 SzGame_GetMode(s32 which) { check(which==1); return 1; }
u8 SzEffect_GetBlackOutForMonster(void) { return 128; }
void SzEffect_SetIntensityOnly(s32 group, f32 gain) {
    check((group==4 || group==5) && gain==1.0f);
}
s32 SzDuel_GetUnit(s32 side, s32 slot) {
    for(unsigned i=0; i<2; ++i)
        if(fighters[i].team==side && fighters[i].slot==slot) return (s32)&fighters[i];
    return 0;
}
s32 SzModel_IsModelDisp(s32 slot) { return slot==31 || slot==22; }
static int visit(void *ctx, unsigned slot, const float pos[3], const int rot[3], uint32_t flags) {
    unsigned *draws=ctx;
    /* Board order is the reverse of battle side order here. Neither
     * busy combatant should inherit the previous tile offset or facing. */
    check(slot==(*draws ? 31 : 22) && flags==0x80fffff6u);
    check(pos && !pos[0] && !pos[1] && !pos[2] && rot && !rot[1]);
    ++*draws;
    return 0;
}
int dotr_szmodel_battle_actor_ready(int slot, unsigned card) {
    check((slot==31 && card==61) || (slot==22 && card==75));
    return slot==waiting ? -EAGAIN : 0;
}
Vec4f *SzView_GetSP(s32 v) { return NULL; }
s32 SzDuel_GetLP(s32 side) { return 4000; }
u8 SzDuel_GetPlayer(s32 side) { return 100; }
s32 SzGame_GetMenuNum(s32 option) { check(option == 0x16); return 1; }
s32 SzGame_SetMenuNum(s32 option, s32 value) {
    check(option == 5 && value == terrain);
    return 1;
}
void SzGame_ReqBGM(int track, int start) { check(track == 5 && start == 1); ++music; }
void SzGame_ComInit(void) { ++com; }
void SzBattle_Init(s32 stage) { check(stage == terrain && stage == published); ++starts; }
void SzBattle_Entry(s32 side, s32 unit) { check(side == (units & 1)); ++units; }
s32 SzModel_LoadOverlayB(s32 model) { return 1; }
void SzEffect_SetPauseFor3DBattle(s32 on) {}
s32 SzFile_InqRequestEx(void) { return 1; }
s32 SzDuel_GetPlayMotion(s32 a, s32 b, s32 c, s32 d, s32 x, s32 z, s32 final) {
    check(published == -1 && final == 1);
    ++results;
    return 4;
}
s32 SzText_SleepRequest(s32 category, s32 id, s32 enabled) { return 1; }
s32 SzText_FreeRequest(s32 category, s32 id) { return 1; }
s32 SzEffect_Destroy2(s32 kind, s32 card) { return 1; }
s32 SzView_FreeRequest(s32 owner, s32 target) { return 1; }
void SzEffect_SetPointLightForMonster(s32 value) {}
void SzEffect_SetPointLightForBattle(s32 value) {}
void SzGame_SetAutoBlur(s32 level) {}
void SzBattle_Return(s32 side, s32 restore) { check(side == (returns & 1)); ++returns; }
s32 SzDuel_SetCardBusyFlag(s32 side, s32 unit, s32 on) { return 1; }
void lSzDuel_InitCom(s32 arg) {}
void SzEffect_SetBlackOutForMonster(s32 value) {}
void SzEffect_SetBlackOutForDuel(s32 value) {}
void lSzDuel_LockCamera2(s32 frames, s32 x, s32 z, s32 x2, s32 z2) { ++locks; }

static void duel_steps(void) {
    static _Alignas(4) u8 view[2][0x44];
    u8 *d = duelState.b;
    d[0xd57] = 0x15; /* board running, past the leader introductions */
    for (unsigned side = 0; side < 2; ++side) {
        Unit *u = fighters+side;
        *(Unit **)(d + 0x6c8 + 4 * side) = u;
        u->cardModel = (void *)view[side];
        u->team = side ? 0 : 1;
        u->slot = side ? 3 : 0;
        u->cardNo = side ? 75 : 61;
        u->modelId = side ? 22 : 31;
        u->ctlGoalM = 128;
        u->xOffsetTerrain = u->VisualRelated = 17;
        u->modelStatusFlags.fModelBusy = 1;
    }
    unsigned before = effects;
    for (unsigned i = 0; i < 10; ++i) {
        boardSquares[0][0].field = terrain = i;
        d[0xd38] = 2;
        entering = -EAGAIN;
        unsigned prior = enters;
        waiting = 31;
        SzDuel_Act();
        waiting = 22;
        SzDuel_Act();
        check(enters == prior && d[0xd38] == 2 && starts == i && music == i && units == 2*i);
        waiting = 0;
        SzDuel_Act();
        SzDuel_Act();
        check(d[0xd38] == 2 && music == i && starts == i && units == 2*i && com == 2*i);
        entering = 0;
#ifndef DOTR_TEST_BATTLE_ROOM
        published = i;
#endif
        SzDuel_Act();
        SzDuel_Act();
        check(d[0xd38] == 3 && music == i+1 && starts == i+1 && units == 2*i+2);
        check(battle_effects == i+1 && com == 2*i+1);
        unsigned draws=0;
        check(!dotr_duel_capture_units(visit,&draws) && draws==2);
        /* Combat itself is outside this control. Resume at completed fade. */
        d[0xd38] = 7;
        leaving = -EAGAIN;
        SzDuel_Act();
        SzDuel_Act();
        check(d[0xd38] == 7 && returns == 2*i && results == 2*i && locks == i);
        leaving = 0;
#ifndef DOTR_TEST_BATTLE_ROOM
        published = -1;
#endif
        SzDuel_Act();
        SzDuel_Act();
        check(d[0xd38] == 8 && returns == 2*i+2 && results == 2*i+2 && locks == i+1);
        check(!loads && effects == before+i+1 && com == 2*i+2);
    }
}

int main(void) {
    dotr_practice_mode_t mode = {.begin = begin, .poll = ready, .close = close_board};
    check(dotr_practice_battle_enter(0) == -ESTALE);
    check(dotr_practice_battle_leave() == -ESTALE);
    check(dotr_practice_mode_install(&mode) == 0);
    SzDuel_SetupDuel(1, 0, DOTR_SETUP_FIRST_PRACTICE, NULL);
    check(dotr_practice_battle_enter(0) == -ENOTSUP);
    check(dotr_practice_mode_close() == 0 && retired == 1);
    check(dotr_practice_mode_install(NULL) == 0);
    mode.battle_enter = enter;
    check(dotr_practice_mode_install(&mode) == -EINVAL);
    mode.battle_leave = leave;
    check(dotr_practice_mode_install(&mode) == 0);
    SzDuel_SetupDuel(1, 55, DOTR_SETUP_DUEL, NULL);
    check(dotr_practice_mode_poll() == 0 && dotr_practice_mode_active());
    check(dotr_practice_battle_enter(10) == -EINVAL && !enters);
    for (unsigned i = 0; i < 10; ++i) {
        unsigned start = enters;
        entering = -EAGAIN;
        check(dotr_practice_battle_enter(i) == -EAGAIN);
        check(dotr_practice_battle_enter((i + 1) % 10) == -ESTALE && enters == start + 1);
        entering = 0;
        check(dotr_practice_battle_enter(i) == -ESTALE);
        published = i;
        check(dotr_practice_battle_enter(i) == 0);
        leaving = -EAGAIN;
        check(dotr_practice_battle_leave() == -EAGAIN);
        check(dotr_practice_battle_enter(i) == -ESTALE);
        leaving = 0;
        check(dotr_practice_battle_leave() == -EBUSY);
        published = -1;
        check(dotr_practice_battle_leave() == 0);
        check(dotr_practice_battle_leave() == -ESTALE);
        check(closes == 1 && retired == 1 && !loads && effects == 2);
    }
#ifdef DOTR_TEST_BATTLE_ROOM
    with_room = 1;
#endif
    duel_steps();
#ifdef DOTR_TEST_BATTLE_ROOM
    with_room = 0;
#endif
    /* Abort a partially loaded stage. Keep the board until both drains finish. */
    entering = 1;
    check(dotr_practice_battle_enter(3) == -EIO);
    leaving = -EAGAIN;
    check(dotr_practice_mode_close() == -EAGAIN && closes == 1);
    check(dotr_practice_mode_install(NULL) == -EBUSY);
    check(dotr_practice_battle_enter(3) == -ESTALE);
    leaving = 1;
    check(dotr_practice_mode_close() == -EIO && closes == 1);
    leaving = 0;
    closing = -EAGAIN;
    check(dotr_practice_mode_close() == -EAGAIN && closes == 2 && retired == 1);
    unsigned drained = leaves;
    closing = 0;
    check(dotr_practice_mode_close() == 0 && leaves == drained && retired == 2);
    for (unsigned map = 0; map < 56; ++map) {
        SzDuel_SetupDuel(1, map, DOTR_SETUP_DUEL, NULL);
        check(dotr_practice_mode_active() && !loads && effects == map + 13);
        check(!dotr_practice_mode_close() && retired == map + 3);
    }
    check(!dotr_practice_mode_active() && dotr_practice_mode_install(NULL) == 0);
    SzDuel_SetupDuel(1, 0, 0, NULL);
    check(loads == 4 && effects == 69);
    battle_result();
    return 0;
}
