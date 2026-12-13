/* Exercise the actual duel reservation owner with delayed renderer endpoints. */
#include "common.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/practice_mode.h"
#include "dreamcast/practice_model_groups.h"
#include <errno.h>

volatile unsigned cases, failures;
static int published = -1, entering, leaving, closing;
static unsigned enters, leaves, closes, retired, loads, effects;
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
    check(!kind && card == 620 && !mode && !data);
    ++effects;
    return 1;
}
s32 SzModel_LoadMerge(s32 group, s32 set, s32 force) { ++loads; return 1; }
s32 SzModel_Load(s32 slot, s32 kind, s32 number, s32 packed) { ++loads; return 1; }

static int ready(void) { return 0; }
static int begin(const int pair[2]) { return dotr_szmodel_prepare_practice_groups(pair); }
static int close_board(void) { check(published < 0); ++closes; return closing; }
static int enter(unsigned stage) { ++enters; check(stage < 10); return entering; }
static int leave(void) { ++leaves; return leaving; }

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
    SzDuel_SetupDuel(1, 0, DOTR_SETUP_FIRST_PRACTICE, NULL);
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
    check(!dotr_practice_mode_active() && dotr_practice_mode_install(NULL) == 0);
    SzDuel_SetupDuel(1, 0, 0, NULL);
    check(loads == 4 && effects == 3);
    battle_result();
    return 0;
}
