/* Link the real Main_LoopProc -> Main_Draw -> record_world, controlling only
 * the game services and renderer. Stop before any live device call. */
#include <stdint.h>
#include <string.h>
#include "dreamcast/file_disc.h"
#include "dreamcast/title.h"

extern void Main_LoopProc(void);
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x)) { ++failures; if(!first) first=__LINE__; } } while(0)
static int mode, scope;
static unsigned ticks, pads, sounds, files, views, requests, fades, records, flips, vsyncs, frames;
static unsigned waits, ready;
_Alignas(32) unsigned char duelState[0x10000], g_SDValue[256];

#define ZERO(name) int name(void) { return 0; }
ZERO(SzGame_GetStabilizer)
ZERO(SzGame_InqAutoBlur)
ZERO(SzEffect_IsUse2)
ZERO(SzModel_GetDrawFlag)
ZERO(SzGame_GetFrameCount)
ZERO(dotr_game_campaign_step)
ZERO(dotr_game_cold_loading)
ZERO(dotr_game_vmu_layer)
ZERO(dotr_loading_atlas_service)
ZERO(dotr_game_refresh_count)
ZERO(dotr_map_departing)
#define NOOP(name) void name(void) {}
NOOP(SzGame_SetFrameSpeed)
NOOP(SzGame_SetStabilizer)
NOOP(SzGame_VSync)
NOOP(SzPad_VSync)
NOOP(func_0019A5C8)
NOOP(dotr_bgm_refill_due)
NOOP(dotr_game_loading_sync)
NOOP(dotr_pad_select_context)
NOOP(dotr_rule_cards_begin_tick)
NOOP(dotr_szmodel_clear_order_hints)
NOOP(dotr_text_finish_effect_requests)
NOOP(SzView_DoRequest)
#define NEVER(name) int name(void) { CHECK(0); return -1; }
NEVER(dotr_native_unsupported)
NEVER(dotr_game_boot_dialogs)
ZERO(dotr_game_card_popups)
NEVER(dotr_game_loading_advance)
NEVER(dotr_native_boot_record)
static unsigned idle, snapshots;
void dotr_native_loading_idle_wait(void) { CHECK(mode==10 && scope); ++idle; }
NEVER(dotr_native_loading_record)
int dotr_game_title_snapshot(dotr_title_state_t *title) {
    CHECK(mode==10 && !snapshots);
    ++snapshots;
    title->selected=2;
    return 1;
}
int dotr_native_title_record(const dotr_title_state_t *title) {
    CHECK(scope && title->selected==2 && !ready);
    if(waits) { --waits; return 1; }
    ready=1;
    return 0;
}
NEVER(dotr_native_vmu_record)

int SzGame_GetMode(int active) { CHECK(active==1); return mode; }
void SzPad_Status(void) { ++pads; }
void SzSound_VSync(void) { ++sounds; }
void __wrap_SzFile_DoRequest(void) { ++files; }
void SzGame_ModeAct(void) { CHECK(!scope); ++ticks; }
void SzDuel_DoUnitRequest(void) { ++requests; }
void dotr_shared_effect_draw_scope(int active) { CHECK(scope!=active); scope=active; }
int dotr_native_world_accepts(int m) { CHECK(m==mode); return 1; }
int dotr_native_world_before_view(int m) { CHECK(m==mode && scope); ++views; return 0; }
int dotr_apply_game_view(int index) { CHECK(!index && views+(mode==10)==ticks); return 1; }
int dotr_native_world_record(int m) {
    ++records;
    CHECK(m==mode && scope && !ready);
    if(waits) { --waits; return 1; }
    ready=1;
    return 0;
}
void dotr_mode_fade_sync(unsigned unused) { (void)unused; CHECK(ready && scope && fades==flips); }
void SzFade_DispAll(void) { CHECK(ready && scope); ++fades; }
int dotr_native_game_flip(void) {
    CHECK(!scope && ready && fades==flips+1);
    ++flips;
    ready=0;
    return 1;
}
void SzGame_AddFrameCount(void) { ++frames; }
void SzPad_Act(void) { ++vsyncs; }

extern void SzFile_Init(void);
signed char *RhMem_FillMemory(signed char *p, signed char v, int n) { return memset(p,v,n); }
char *SzMem_StrDup(char *src) {
    static char storage[64];
    return strcpy(storage,src);
}
static void no_read(void *request, int ok) {
    (void)request; (void)ok;
    CHECK(0);
}
__attribute__((noinline)) void resume_result(void) { __asm__ volatile ("" ::: "memory"); }
int check_loop(void) {
    const int modes[] = {1,11,1,11};
    for(unsigned i=0; i<4; ++i) {
        mode=modes[i];
        waits=i;
        unsigned previous=records;
        for(unsigned j=0; j<=i; ++j) {
            Main_LoopProc();
            CHECK(records==previous+j+1);
            CHECK(ticks==i+1 && requests==ticks && views==ticks);
            CHECK(pads==ticks && files==ticks && sounds==ticks);
            CHECK(flips==i+(j==i) && frames==flips && vsyncs==flips && fades==flips);
            CHECK(scope==(j<i));
        }
    }
    mode=10;
    waits=2;
    for(unsigned i=0; i<3; ++i) {
        Main_LoopProc();
        CHECK(snapshots==1 && ticks==5 && pads==5 && requests==5);
        CHECK(sounds==5+i && files==5+i && idle==(i<2 ? i+1 : 2));
        CHECK(scope==(i<2) && flips==4+(i==2) && fades==flips && frames==flips);
    }
    /* Queue an ordinary named request without issuing it to the device.
     * No exact ticket or active DMA exists yet, but prefetch must defer. */
    CHECK(!dotr_file_exact_idle());
    SzFile_Init();
    CHECK(dotr_file_exact_idle());
    CHECK(dotr_file_queue_named_range("SOUND/CARD/SECTL.AFS",2056192,8192,2048,0x1000,no_read,0));
    CHECK(!dotr_file_exact_idle());
    resume_result();
    return failures!=0;
}
