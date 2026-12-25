/* Focused SH-4 simulator control: use the real manager and drive its
 * scheduler, geometry and display boundaries without a disc. */
#define DOTR_DCO_STOCK_PILOT
#define DOTR_DCO_SHARED_WINDOW
#ifndef DOTR_SECTL_AFS
#define DOTR_SECTL_AFS
#endif
#define DOTR_DREAMCAST_PRACTICE_CLASH
#ifndef DOTR_TEST_CLASH_ONLY
#define DOTR_DREAMCAST_PRACTICE_C513
#define DOTR_DREAMCAST_PRACTICE_C500
#define DOTR_DREAMCAST_PRACTICE_C557
#define DOTR_DREAMCAST_PRACTICE_FLAMES
#define DOTR_DREAMCAST_PRACTICE_C523
#define DOTR_DREAMCAST_PRACTICE_HOMING
#define DOTR_DREAMCAST_PRACTICE_SEALS
#define DOTR_DREAMCAST_PRACTICE_C601
#define DOTR_DREAMCAST_PRACTICE_C603
#define DOTR_DREAMCAST_PRACTICE_C613
#ifndef DOTR_TEST_NO_CRUSH
#define DOTR_DREAMCAST_PRACTICE_C612
#endif
#endif
#include "../../src/battle/szeffect.c"

volatile unsigned checks, failures;
static unsigned mode, stale, depth, pushes, pops, invoked, before, after;
static unsigned added_on_close, closed, phase, expected_slot, expected_card;
static unsigned next_cohort_slot = 24, added_on_invoke;
static int play_status, play_result, before_status, after_status;
#define CHECK(x) do { ++checks; if (!(x)) ++failures; } while (0)

static Entry_001F40D0 *slot(unsigned i) { return SLOTS_AS(Entry_001F40D0) + i; }
static void book(unsigned i, unsigned card, unsigned kind) {
    *slot(i) = (Entry_001F40D0){ .kind = kind, .target = card, .model = 23, .motion = 39 };
}

static int begin(void *, unsigned, unsigned);
static int finish(void *, unsigned, unsigned, int);
static _Noreturn __attribute__((noipa)) void done(void) { for (;;) { } }
static const dotr_campaign_effect_capture_t capture = { begin, finish, NULL };

static int begin(void *context, unsigned i, unsigned card) {
    (void)context;
    ++before;
    CHECK(depth == 1 && phase == 0 && i == expected_slot && card == expected_card);
    CHECK((mode == 1 ? dotr_practice_effects_draw(&capture) : dotr_campaign_effects_draw(&capture)) == -EBUSY);
    if (!before_status)
        phase = 1;
    return before_status;
}
static int finish(void *context, unsigned i, unsigned card, int status) {
    (void)context;
    ++after;
    CHECK(depth == 1 && phase == 2 && i == expected_slot && card == expected_card);
    CHECK(status == play_status);
    phase = 0;
    if (next_cohort_slot < 24) {
        expected_slot = next_cohort_slot;
        expected_card = slot(expected_slot)->target;
        next_cohort_slot = 24;
    }
    return after_status;
}

s64 SzGame_GetMode(s32 which) { CHECK(which == 1); return mode; }
void RhGeom_PushMatrix(s32 n) { CHECK(n == 0 && depth == 1); ++pushes; }
void RhGeom_PopMatrix(void) { CHECK(depth == 1); ++pops; }
void dotr_shared_effect_draw_scope(int entering) {
    depth += entering ? 1u : -1u;
    CHECK(depth == (unsigned)entering);
}
void dotr_pilot_service_closes(void) {
    if (added_on_close) {
        book(3, added_on_close, 1);
        added_on_close = 0;
    }
}
int dotr_pilot_matches(unsigned i, unsigned card) {
    return i != stale && card == slot(i)->target;
}
int dotr_pilot_is_owned(unsigned i) { return slot(i)->kind != 0; }
int dotr_pilot_is_closing(unsigned i) { (void)i; return 0; }
int dotr_pilot_invoke(unsigned i, int32_t flags, int32_t *out) {
    const int gravity = slot(i)->target == DOTR_EFFECT_GRAVITY;
    if (gravity) {
        CHECK(!phase && i == expected_slot);
        ++expected_slot;
    } else {
        CHECK(phase == 1 && i == expected_slot);
    }
    CHECK(flags == (slot(i)->noLoad ? -2 : slot(i)->reload ? -3 : -1));
    CHECK(SzEffect_GetTarget() == 23 && SzEffect_GetFrom() == 39);
    *out = play_result;
    ++invoked;
    if (!gravity) phase = 2;
    if (added_on_invoke) {
        book(20, added_on_invoke, 1);
        added_on_invoke = 0;
    }
    return play_status;
}
int dotr_pilot_close(unsigned i, int completion) {
    CHECK(i + (slot(i)->target == DOTR_EFFECT_GRAVITY) == expected_slot &&
          completion == 1 && !slot(i)->kind);
    ++closed;
    return 0;
}
_Noreturn void dotr_pilot_fault(int group, int card, int status) {
    (void)group; (void)card; (void)status;
    CHECK(0);
    done();
}

#define UNUSED_CALL(name, ret, args) ret name args { CHECK(0); return 0; }
UNUSED_CALL(SzModel_GetAnim, s8, (s32 i))
UNUSED_CALL(SzModel_GetAnimDir, s64, (s32 i))
UNUSED_CALL(SzModel_GetAnimParam, s8, (s32 i, s32 n))
UNUSED_CALL(SzModel_GetAnimFrame, f32, (s32 i))
UNUSED_CALL(SzModel_GetAnimFrameMax, s32, (s32 i, s32 n))
UNUSED_CALL(SzModel_SetAnimSpeed, s32, (s32 i, f32 n))
UNUSED_CALL(SzModel_SetAnimIntrReverse, s32, (s32 i))
UNUSED_CALL(SzModel_SetAnimIntrParam, s32, (s32 i, s32 n, s32 k))
UNUSED_CALL(SzModel_SetAnimIntr, s32, (s32 i, s32 n))
UNUSED_CALL(SzModel_SetStoneFlag, s32, (s32 i, s64 n))
UNUSED_CALL(SzModel_SetMotionDelay, s32, (s32 i, s8 n))
UNUSED_CALL(SzModel_SetAnimFrame, s32, (s32 i, f32 n))
UNUSED_CALL(SzView_FreeRequest, s32, (s32 a, s32 b))
UNUSED_CALL(SzView_ReqCamera, s32, (s32 a, s32 b, s32 c, s32 d, s32 e, void *p))
UNUSED_CALL(SzDuel_GetUnitModelID, s32, (s32 side, s32 unit))
UNUSED_CALL(SzDuel_GetUnit, s32, (s32 side, s32 unit))
UNUSED_CALL(SzBattle_InqEntry, s32, (s32 index))
UNUSED_CALL(SzDuel_GetPlayMotion, s32, (s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g))
UNUSED_CALL(func_0019A5C8, s32, (void))

int main(void) {
    stale = 24;
    mode = 1;
    CHECK(dotr_practice_effects_draw(NULL) == -EINVAL);
    CHECK(dotr_campaign_effects_draw(&capture) == -ENOTSUP);
    book(0, 604, 1);
    book(23, 513, 1);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP);
    book(23, 605, 1);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP);
    book(23, 605, 2);
    stale = 23;
    CHECK(dotr_practice_effects_draw(&capture) == -ESTALE);
    stale = 24;
    slot(23)->source = 1;
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP);
    slot(23)->source = 0;
    CHECK(!before && !after && !invoked && !pushes && !pops && !depth && !slot(0)->time);
    added_on_close = 513;
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP);
    CHECK(!before && !invoked && !pushes && !depth);
    book(3, 0, 0);
    expected_slot = 0;
    expected_card = 604;
    before_status = -ENOSPC;
    CHECK(dotr_practice_effects_draw(&capture) == -ENOSPC);
    CHECK(before == 1 && !after && !invoked && !slot(0)->time);
    before_status = 0;
    play_status = -EIO;
    CHECK(dotr_practice_effects_draw(&capture) == -EIO);
    CHECK(before == 2 && after == 1 && invoked == 1 && !slot(0)->time);
    play_status = 0;
    after_status = -ENOSPC;
    CHECK(dotr_practice_effects_draw(&capture) == -ENOSPC && slot(0)->time == 1);
    after_status = 0;
    play_result = 8;
    slot(0)->noLoad = 1;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && slot(0)->kind == 2 && slot(0)->time == 2);
    book(23, 605, 1);
    expected_slot = 23;
    expected_card = 605;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && !slot(23)->kind && closed == 1);
    book(0, 0, 0);
    mode = 11;
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP);
    book(17, 604, 1);
    CHECK(dotr_campaign_effects_draw(&capture) == -ENOTSUP);
    book(17, 400, 1);
    expected_slot = 17;
    expected_card = 400;
    CHECK(dotr_campaign_effects_draw(&capture) == 0 && closed == 2);
    CHECK(before == 6 && after == 5 && invoked == 5 && pushes == pops && !depth && !phase);

    book(4, 513, 1);
    book(21, 513, 1);
    CHECK(dotr_campaign_effects_draw(&capture) == -ENOTSUP);
    mode = 1;
#ifdef DOTR_DREAMCAST_PRACTICE_C513
    book(22, 513, 2);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP);
    book(22, 604, 2);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP);
    book(22, 0, 0);
    stale = 21;
    CHECK(dotr_practice_effects_draw(&capture) == -ESTALE && invoked == 5);
    stale = 24;
    added_on_close = 605;
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == 5);
    CHECK(!depth && !slot(4)->time && !slot(21)->time);
    book(3, 0, 0);
    expected_slot = 4;
    expected_card = 513;
    next_cohort_slot = 21;
    play_result = 0;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && invoked == 7);
    CHECK(slot(4)->time == 1 && slot(21)->time == 1 && next_cohort_slot == 24);
    expected_slot = 4;
    added_on_invoke = 604;
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == 8);
    CHECK(slot(4)->time == 2 && slot(21)->time == 1 && !slot(20)->time);
    book(4, 0, 0);
    book(20, 0, 0);
    book(21, 0, 0);
    book(10, 500, 1);
    book(19, 500, 2);
    CHECK(check_effect_capture(CAPTURE_PRACTICE, NULL) == 0 && invoked == 8);
    book(19, 557, 2);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == 8);
    book(19, 0, 0);
    expected_slot = 10;
    expected_card = 500;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && invoked == 9 && slot(10)->time == 1);
    book(10, 557, 1);
    stale = 10;
    CHECK(dotr_practice_effects_draw(&capture) == -ESTALE && invoked == 9);
    stale = 24;
    expected_card = 557;
    play_result = 8;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && invoked == 10 && closed == 3);
    book(10, 612, 1);
#ifdef DOTR_DREAMCAST_PRACTICE_C612
    book(23, 612, 1);
    stale = 23;
    CHECK(dotr_practice_effects_draw(&capture) == -ESTALE && invoked == 10);
    stale = 24;
    book(21, 513, 2);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == 10);
    book(21, 0, 0);
    expected_card = 612;
    next_cohort_slot = 23;
    play_result = 0;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && invoked == 12);
    CHECK(slot(10)->time == 1 && slot(23)->time == 1 && next_cohort_slot == 24);
#else
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == 10);
#endif
#else
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == 5);
    book(4, 500, 1);
    book(21, 0, 0);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == 5);
    book(4, 557, 1);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == 5);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C601
    for (unsigned i = 0; i < 24; ++i)
        book(i, 0, 0);
    const unsigned previous_invocations = invoked;
    book(0, 601, 1);
    slot(0)->noLoad = 1;
    expected_slot = 0;
    expected_card = 601;
    play_result = 8;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && invoked == previous_invocations + 1);
    CHECK(slot(0)->kind == 2);
    book(5, 500, 1);
    book(21, 500, 1);
    CHECK(dotr_practice_effects_draw(&capture) == -ENOTSUP && invoked == previous_invocations + 1);
    book(0, 0, 0);
    expected_slot = 5;
    expected_card = 500;
    next_cohort_slot = 21;
    play_result = 0;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && invoked == previous_invocations + 3);
    CHECK(slot(5)->time == 1 && slot(21)->time == 1);
    book(5, 0, 0);
    book(21, 0, 0);
    book(10, 613, 1);
    expected_slot = 10;
    expected_card = 613;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && invoked == previous_invocations + 4);
    CHECK(slot(10)->time == 1);
    book(10, 0, 0);
    book(7, 603, 1);
    expected_slot = 7;
    expected_card = 603;
    CHECK(dotr_practice_effects_draw(&capture) == 0 && invoked == previous_invocations + 5);
    CHECK(slot(7)->time == 1);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    for(unsigned i=0;i<24;++i) book(i,i<22?523:603,i<23);
    struct practice_capture_plan plan = {0};
    CHECK(check_effect_capture(CAPTURE_PRACTICE,&plan)==0 && plan.family==523 &&
          plan.drawable==0x7fffff && plan.breakup==(1u<<22));
    book(23,603,2);
    CHECK(dotr_practice_effects_draw(&capture)==-ENOTSUP);
    book(23,523,1);
    CHECK(dotr_practice_effects_draw(&capture)==-ENOTSUP);
    book(23,605,2);
    CHECK(dotr_practice_effects_draw(&capture)==-ENOTSUP);
    for(unsigned i=0;i<24;++i) book(i,0,0);
    book(3,523,1); book(20,603,1);
    expected_slot=3; expected_card=523; next_cohort_slot=20;
    CHECK(!dotr_practice_effects_draw(&capture) && slot(20)->time==1);
    expected_slot=3; expected_card=523; added_on_invoke=523; next_cohort_slot=20;
    CHECK(dotr_practice_effects_draw(&capture)==-ENOTSUP && !slot(20)->time);
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    for(unsigned i=0;i<24;i++) book(i,0,0);
    const unsigned singles[]={509,547,518,533};
    for(unsigned i=0;i<4;i++) {
        unsigned card=singles[i];
        expected_slot=5;expected_card=card;play_result=0;
        book(5,card,1);book(7,card,1);
        unsigned prior=invoked;
        CHECK(dotr_practice_effects_draw(&capture)==-ENOTSUP && invoked==prior);
        book(7,singles[i^1],2);
        CHECK(dotr_practice_effects_draw(&capture)==-ENOTSUP && invoked==prior);
        book(7,0,0);stale=5;
        CHECK(dotr_practice_effects_draw(&capture)==-ESTALE && invoked==prior);
        stale=24;
        CHECK(!dotr_practice_effects_draw(&capture) && invoked==prior+1 && slot(5)->time==1);
    }
#endif
    /* No material or capture callbacks for a full gravity wave. */
    for (unsigned i=0; i<24; ++i) book(i,572,i<22);
    unsigned calls=invoked, opened=before, finished=after, released=closed;
    mode=11;
    CHECK(dotr_campaign_effects_draw(&capture)==-ENOTSUP);
    mode=1;
    book(22,572,1);
    CHECK(dotr_practice_effects_draw(&capture)==-ENOTSUP);
    book(22,604,2);
    CHECK(dotr_practice_effects_draw(&capture)==-ENOTSUP);
    book(22,0,0);
    stale=21;
    CHECK(dotr_practice_effects_draw(&capture)==-ESTALE && invoked==calls);
    stale=24;
    expected_slot=0;
    play_result=0;
    CHECK(!dotr_practice_effects_draw(&capture) && invoked==calls+22);
    for (unsigned i=0; i<22; ++i) CHECK(slot(i)->time==1);
    expected_slot=0;
    play_result=8;
    CHECK(!dotr_practice_effects_draw(&capture) && closed==released+22);
    CHECK(invoked==calls+44 && before==opened && after==finished);
    for (unsigned i=0; i<22; ++i) CHECK(!slot(i)->kind);
    book(0,572,1);
    expected_slot=0;
    play_status=-EIO;
    CHECK(dotr_practice_effects_draw(&capture)==-EIO && !slot(0)->time);
    CHECK(before==opened && after==finished && pushes==pops && !depth && !phase);
    done();
    return 0;
}
