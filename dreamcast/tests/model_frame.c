/* Exercise the real duel loader, motion step and effect order hints without
 * creating a device or reading model bytes from disc. */
#include "common.h"
#include "dreamcast/model_frame.h"
#include "dreamcast/model_motion_state.h"
#include "dreamcast/practice_actor_game_bridge.h"
#include "battle/model_blur_layout.h"
extern Slot_001EDFD0 motionBlurs[32];

enum { N = 84 };
Obj_0031ABB0 *modelSlots[N];
static u8 slots[N][0x210] __attribute__((aligned(32)));
static u8 expected[N][0x210] __attribute__((aligned(32)));
static volatile unsigned checks, failures, first, clock_reads;
static unsigned loads, queries, ticks;
#define CHECK(c) do { ++checks; if(!(c)) { ++failures; if(!first) first=__LINE__; } } while(0)

u8 SzGame_GetFrameSpeed(void) { ++clock_reads; return ticks; }
s32 SzDuel_GetUnit(s32 side, s32 slot) {
    ++queries;
    CHECK(side == -1 && (slot == 20 || slot == 31));
    return slot == 31;
}

s32 SzModel_Load(s32 slot, s32 kind, s32 number, s32 packed) {
    static const int order[] = {0, 31, 32, 83};
    CHECK(loads < 4 && slot == order[loads]);
    CHECK(kind == -1 && number == -1 && packed == 1);
    ++loads;
    if(slot == 31) {
        slots[32][0x20c] |= 4;
        slots[64][0x20c] &= ~4;
    }
    return 1;
}

static void bookings(void) {
    for(unsigned i = 0; i < N; ++i) {
        modelSlots[i] = (void *)slots[i];
        slots[i][0x20c] = i == 0 || i == 20 || i == 31 || i == 64 || i == 83 ? 4 : 0;
        CHECK(SzModel_IsModelReady(i) == (dotr_szmodel_next_pending(i) == (int)i));
    }
    modelSlots[12] = NULL;
    slots[20][0x1f3] = 4;
    slots[31][0x1f3] = 5;
    CHECK(dotr_szmodel_next_pending(-1) == -1 && dotr_szmodel_next_pending(N) == -1);
    lMain_LoadModel();
    CHECK(loads == 4 && queries == 2);
    for(int i = 0; i < N; ++i) {
        CHECK(SzModel_SetMaxOT(i, i + 1) == !!modelSlots[i]);
        CHECK(SzModel_GetMaxOT(i) == (modelSlots[i] ? i + 1 : -1));
    }
    modelSlots[63] = NULL;
    dotr_szmodel_clear_order_hints();
    for(int i = 0; i < N; ++i)
        CHECK(SzModel_GetMaxOT(i) == (modelSlots[i] ? 0 : -1));
    CHECK(SzModel_SetMaxOT(83, -1) && SzModel_GetMaxOT(83) == 65535);
    CHECK(SzModel_SetMaxOT(83, 27) && SzModel_GetMaxOT(83) == 27);
    dotr_szmodel_clear_order_hints();
    dotr_szmodel_clear_order_hints();
    CHECK(!SzModel_GetMaxOT(83));
}

static void motion(void) {
    const uint32_t counts[8] = {25, 48, 0, 0, 0, 0, 30, 0};
    __builtin_memset(slots, 0, sizeof(slots));
    for(int i = 0; i < N; ++i) {
        if(!modelSlots[i]) continue;
        u8 *p = slots[i];
        p[0x1f2] = i % 9 ? 0 : 0xff;
        p[0x20c] = i % 7 ? 0x12 : 0x0a;
        p[0x20d] = !(i % 11);
        p[0x1f7] = i % 3 ? 0x40 : 0xc0;
        p[0x1fb] = 6;
        p[0x1e0] = i % 4 ? 0 : 6;
        p[0x1e1] = i % 5 ? 1 : 0xff;
        p[0x1e3] = 1;
        *(float *)(p + 0x198) = 0.5f;
        *(float *)(p + 0x19c) = (float)(1 + i % 25);
        *(float *)(p + 0x1a4) = 1.25f;
        *(float *)(p + 0x1a8) = 3.0f;
        if(i & 1) {
            CHECK(dotr_szmodel_set_retained_motion(i, counts));
        } else {
            *(u32 *)(p + 0x138) = 1;
            __builtin_memcpy(modelSlots[i]->vals, counts, sizeof(counts));
            for(int clip = 0; clip < 8; ++clip)
                if(counts[clip]) modelSlots[i]->slots[clip] = (void *)p;
        }
    }
    __builtin_memcpy(expected, slots, sizeof(slots));
    for(unsigned t = 0; t < 40; ++t) {
        ticks = t % 5;
        for(int i = 0; i < N; ++i) {
            if(!modelSlots[i]) continue;
            modelSlots[i] = (void *)expected[i];
            SzModel_Motion(i);
            modelSlots[i] = (void *)slots[i];
        }
        clock_reads = 0;
        dotr_szmodel_advance_all();
        CHECK(clock_reads == 1);
        for(int i = 0; i < N; ++i)
            CHECK(!__builtin_memcmp(slots[i], expected[i], sizeof(slots[i])));
    }
    CHECK(*(float *)(slots[1] + 0x19c) != 2.0f);
    CHECK(!SzModel_Motion(-1) && !SzModel_Motion(N) && !SzModel_Motion(12));
}

static void controls(void) {
    Obj_0031ABB0 *actor = modelSlots[21];
    actor->lv[0] = 1;
    actor->lv[1] = -1;
    actor->pad040[0xEF] = 0;
    CHECK(dotr_szmodel_actor_clips(21, false) == DOTR_ACTOR_SKIP_SAMPLE);
    CHECK(dotr_szmodel_actor_clips(21, true) == 2);
    actor->pad040[0xEF] = 1;
    CHECK(dotr_szmodel_actor_clips(21, false) == 2);
    actor->lv[1] = 0;
    CHECK(dotr_szmodel_actor_clips(21, false) == 3);
    motionBlurs[31] = (Slot_001EDFD0){.index=21, .level={6,1}, .timer=9};
    CHECK(dotr_szmodel_actor_clips(21, false) == 3);
    CHECK(dotr_szmodel_actor_clips(21, true) == 67 && motionBlurs[31].timer == 9);
    actor->lv[0] = -1;
    CHECK(dotr_szmodel_actor_clips(21, false) == 1);
    CHECK(!dotr_szmodel_actor_clips(19, true) && !dotr_szmodel_actor_clips(33, true));
    /* Slot 1 has Compact frame counts only. Slot 2 has a legacy backing. */
    for(int i=1; i<=2; ++i) {
        Obj_0031ABB0 *obj=modelSlots[i];
        obj->lv[0]=0;
        obj->lv[1]=6;
        CHECK(SzModel_GetAnimFrameMax(i,-1)==24 && SzModel_GetAnimFrameMax(i,6)==29);
        CHECK(SzModel_SetAnimSpeed(i,1.5f) && *(float *)(slots[i]+0x198)==1.5f);
        CHECK(SzModel_SetAnimFrame(i,45) && SzModel_GetAnimFrame(i)==24);
        CHECK(SzModel_SetAnimFrame(i,0) && SzModel_GetAnimFrame(i)==1);
        CHECK(SzModel_SetAnimFrameParam(i,1,27.5f) && SzModel_GetAnimFrameParam(i,1)==27.5f);
        CHECK(!SzModel_SetAnimFrameParam(i,-1,5) && !SzModel_SetAnimFrameParam(i,4,5));
        CHECK(SzModel_GetAnimFrame(i)==1);
        for(int j=0; j<3; ++j) {
            obj->lv[0]=j==0 ? -1 : j==1 ? 2 : 8;
            CHECK(SzModel_GetAnimFrameMax(i,-1)==-1 && SzModel_GetAnimFrame(i)==-1);
            CHECK(!SzModel_SetAnimFrame(i,5) && !SzModel_SetAnimSpeed(i,2));
        }
    }
    modelSlots[1]->lv[0]=0;
    CHECK(dotr_szmodel_set_retained_motion(1,NULL));
    CHECK(!SzModel_SetAnimFrame(1,2) && SzModel_GetAnimFrameMax(1,-1)==-1);
}

__attribute__((noinline)) void model_frame_done(void) { __asm__ volatile(""); }
int main(void) {
    bookings();
    motion();
    controls();
    model_frame_done();
    return failures != 0;
}
