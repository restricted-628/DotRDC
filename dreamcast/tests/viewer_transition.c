/* Run the real game stack, dispatch, deck load and camera/termination bodies.
 * The display, reader and SzModel callbacks are controlled here. */
#include "common.h"
#include "dreamcast/viewer_entry.h"
#include "dreamcast/deck_entry.h"
#include "dreamcast/native_scene.h"
#include <errno.h>
#include <setjmp.h>

extern u8 g[] __asm__("_gameState");
static unsigned checks, failures, first_line;
#define CHECK(e) do { ++checks; if(!(e)) { if(!failures) first_line=__LINE__; ++failures; } } while(0)
static unsigned fades, sound, loads, merges, entered, pumps, polls, left, resets, resumes, draws;
static int busy, ready, has_host, fault, expected_id;
static jmp_buf stop;
static unsigned token;
static struct dotr_viewer_host *const host = (void *)&token;

__attribute__((noinline)) int viewer_transition_result(void) { return failures != 0; }
int unexpected(void) { CHECK(0); longjmp(stop,2); }
int ignore(void) { return 0; }
void dotr_native_unsupported(const char *operation) {
    CHECK(fault && !__builtin_strcmp(operation, "viewer model readiness"));
    longjmp(stop,1);
}
struct dotr_viewer_host *dotr_viewer_deck_host(void) { return has_host ? host : NULL; }
int dotr_szmodel_viewer_supported(unsigned xax) { return xax == 0; }
static unsigned deck_polls,retirements;
int dotr_deck_poll(void) {
    CHECK(resumes==2 && SzGame_GetMode(1)==6 && !busy);
    return ++deck_polls==1 ? -EAGAIN : 0;
}
int dotr_text_prepare_native_gallery(void) {
    CHECK(deck_polls==2 && !loads && !merges);
    return ++retirements==1 ? -EAGAIN : 0;
}
int dotr_deck_leave(void) { CHECK(!entered && SzGame_GetMode(1)==6); return 0; }
int dotr_deck_open_viewer(struct dotr_viewer_host *h, unsigned xax) {
    CHECK(h == host && !xax && !loads && !merges && g[0x222] == 1);
    return ++entered == 1 ? -EAGAIN : 0;
}
int dotr_viewer_poll(void) {
    CHECK(!busy && !draws && !loads && !merges && SzGame_GetMode(1) == 7);
    if(++polls == 1) return -EAGAIN;
    if(fault) return -EIO;
    ready = 1;
    return 0;
}
int dotr_viewer_leave(void) {
    CHECK(!resets && SzGame_GetMode(1) == 7);
    return ++left == 1 ? -EAGAIN : 0;
}
int dotr_viewer_restore(struct dotr_viewer_host *h) {
    CHECK(h == host && left == 2 && resets == 1 && SzGame_GetMode(1) == 6);
    return ++resumes == 1 ? -EAGAIN : 0;
}
s32 SzFile_InqRequestEx(void) { return busy; }
s32 SzFile_DoRequestS(void) { ++pumps; return 0; }
s32 SzSound_TransferSEGrp(s32 channel, s32 id, s32 force) {
    CHECK(channel==2 && !force && id==expected_id);
    ++sound;
    return 1;
}
s32 SzFade_Entry(s32 channel, s32 dir, u8 step, u8 start, u8 duration, void *arg) {
    CHECK(!channel && dir==1 && step==1 && !start && duration==60 && !arg);
    ++fades;
    return 1;
}
s32 SzModel_Load(s32 slot, s32 kind, s32 number, s32 packed) {
    CHECK(slot==29 && kind==-1 && number==expected_id && packed==1);
    ++loads;
    return 1;
}
s32 SzModel_LoadMerge(s32 group, s32 set, s32 force) {
    CHECK(group==4 && set==1 && !force);
    ++merges;
    return 1;
}
s32 SzModel_SetDrawFlag(s32 index, s32 on) {
    if(on) {
        CHECK(ready && ((index>=34 && index<=73) || index==29));
        ++draws;
    }
    return 1;
}
s32 SzModel_Preset(s32 index, s32 kind, s32 number) {
    CHECK(index==29 && kind==-1 && number==999 && left==2 && !resumes);
    ++resets;
    return 1;
}
static void deck(void) {
    __builtin_memset(g,0,0x230);
    g[0x222]=1;
    g[0x1f2]=g[0x21f]=6;
    fades=sound=loads=merges=entered=pumps=polls=left=resets=resumes=draws=0;
    expected_id=ready=busy=0;
}
static void enter(void) {
    dotr_card_popups_t empty;
    deck();
    dotr_game_push_viewer(0);
    CHECK(sound==1 && !loads && !entered && fades==1 && g[0x1fb]==2);
    CHECK(g[0x220]==7 && g[0x221]==1);
    SzGame_SetMode(7,1);
    CHECK(entered==2 && pumps==1 && !draws && !merges && g[0x222]==2);
    CHECK(!dotr_game_boot_dialogs(&empty) && !empty.count);
    busy=1;
    SzGame_ModeAct();
    CHECK(!polls);
    busy=0;
    SzGame_ModeAct();
    CHECK(polls==1 && !draws && ((g[0x22c]>>4)&3)==3);
    SzGame_ModeAct();
    CHECK(polls==2 && draws==41 && ((g[0x22c]>>4)&3)==2);
    CHECK(dotr_game_boot_dialogs(&empty)<0);
}
int main(void) {
    int reason=setjmp(stop);
    if(reason) {
        CHECK(reason==1 && left==2 && !draws && !loads && !merges && !resumes);
        return viewer_transition_result();
    }
    deck();
    g[0x222]=7;
    dotr_game_push_viewer(0);
    CHECK(!loads && !fades && !sound);
    deck();
    CHECK(!dotr_game_push_viewer(0));
    CHECK(!loads && !sound && !fades && !entered);
    has_host=1;
    deck();
    expected_id=1;
    CHECK(!dotr_game_push_viewer(SzDuel_Xax2New(1)));
    CHECK(!loads && !sound && !fades && !entered);
    deck();
    dotr_game_push_viewer(0);
    SzGame_Push(7,2); /* A later unrelated push cancels the earlier claim. */
    ready=1;
    SzGame_SetMode(7,1);
    CHECK(!entered && !polls && merges==1 && draws==41);
    enter();
    SzGame_Pop();
    CHECK(g[0x220]==6 && g[0x221]==255 && fades==2);
    SzGame_SetMode(6,-1);
    CHECK(pumps==3 && resumes==2 && resets==1 && !merges && !loads && sound==1);
    CHECK(g[0x222]==1 && SzGame_GetMode(1)==6);
    dotr_card_popups_t blank;
    busy=1;
    SzGame_ModeAct();
    CHECK(!deck_polls && !dotr_game_boot_dialogs(&blank) && !blank.count);
    busy=0;
    SzGame_ModeAct();
    CHECK(deck_polls==1 && !retirements && ((g[0x22c]>>4)&3)==3);
    SzGame_ModeAct();
    CHECK(deck_polls==2 && !retirements && ((g[0x22c]>>4)&3)==2);
    SzGame_ModeAct();
    CHECK(retirements==1 && ((g[0x22c]>>4)&3)==2);
    SzGame_ModeAct();
    CHECK(retirements==2 && ((g[0x22c]>>4)&3)==1 && !merges);
    fault=1;
    enter();
    CHECK(0);
    return viewer_transition_result();
}
