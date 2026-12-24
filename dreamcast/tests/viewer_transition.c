/* Run the real game stack, dispatch, deck load and camera/termination bodies.
 * The display, reader and SzModel callbacks are controlled here. */
#include "common.h"
#include "dreamcast/viewer_entry.h"
#include "dreamcast/deck_entry.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/practice_mode.h"
#include "dreamcast/loading.h"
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
static unsigned editor_opens, editor_polls, editor_leaves, editor_init;
static unsigned custom_opens,custom_leaves,custom_polls,custom_returns;
void SzDuel_InitCustomDuel(int mode) {
    CHECK(mode==-1 && SzGame_GetMode(1)==9);
    ++custom_returns;
}
static unsigned trade_opens,trade_polls,trade_retire,trade_init;
static unsigned slot_opens,slot_polls,slot_init;
int dotr_slot_enter(void) {
    CHECK(SzGame_GetMode(1)==15 && !slot_init);
    return ++slot_opens==1 ? -EAGAIN : 0;
}
void ShSlot_Init(s32 use) { CHECK(slot_opens==2 && !use); ++slot_init; }
static unsigned texture_sets, bgm_requests;
int dotr_trade_enter(void) {
    CHECK(SzGame_GetMode(1)==8 && !trade_init);
    return ++trade_opens==1 ? -EAGAIN : 0;
}
void SzDuel_InitTrade(void) { CHECK(trade_opens==2); ++trade_init; }
int dotr_custom_enter(void) {
    CHECK(SzGame_GetMode(1)==9 && editor_leaves==2);
    return ++custom_opens==1 ? -EAGAIN : 0;
}
int dotr_editor_enter(void) {
    CHECK(SzGame_GetMode(1)==13 && !editor_init);
    return ++editor_opens==1 ? -EAGAIN : 0;
}
void SzDuel_InitMapEdit(s32 keep) {
    CHECK(!keep && editor_opens==2 && !editor_init);
    ++editor_init;
}
void SzDuel_TermMapEdit(void) { CHECK(editor_leaves==2); }
int dotr_deck_poll(void) {
    if(SzGame_GetMode(1)==15) {
        CHECK(slot_init==1 && !busy);
        return ++slot_polls<=24 ? -EAGAIN : 0;
    }
    if(SzGame_GetMode(1)==8) {
        CHECK(trade_init==1 && !busy);
        if(++trade_polls==1) {
            busy=1; /* A queued transfer is not a fresh poll opportunity. */
            return -EAGAIN;
        }
        return 0;
    }
    if(SzGame_GetMode(1)==9) {
        CHECK(custom_opens==2 && !busy);
        return ++custom_polls==1 ? -EAGAIN : 0;
    }
    if(SzGame_GetMode(1)==13) {
        CHECK(editor_init==1 && !busy);
        return ++editor_polls==1 ? -EAGAIN : 0;
    }
    CHECK(resumes==2 && SzGame_GetMode(1)==6 && !busy);
    return ++deck_polls==1 ? -EAGAIN : 0;
}
int dotr_text_prepare_native_gallery(void) {
    if(SzGame_GetMode(1)==8) {
        CHECK(trade_polls==2 && !texture_sets);
        return ++trade_retire==1 ? -EAGAIN : 0;
    }
    CHECK(deck_polls==2 && !loads && !merges);
    return ++retirements==1 ? -EAGAIN : 0;
}
int dotr_deck_leave(void) {
    if(SzGame_GetMode(1)==9) return ++custom_leaves==1 ? -EAGAIN : 0;
    if(SzGame_GetMode(1)==13) return ++editor_leaves==1 ? -EAGAIN : 0;
    CHECK(!entered && SzGame_GetMode(1)==6);
    return 0;
}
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
static unsigned slice_us;
uint64_t dotr_game_elapsed_us(void) { return slice_us; }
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
static int claimed, decline, setup, picture_polls, model_polls, bgm_wait;
#ifdef DOTR_NATIVE_TEXTURES
enum { legacy_pictures=0 };
#else
enum { legacy_pictures=1 };
#endif
static int board_map, rose, expected_music=7, ordinary;
static unsigned board_opens, board_closes;
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
enum { cooked_effects=1 };
#else
enum { cooked_effects=0 };
#endif
int dotr_practice_mode_active(void) { return claimed; }
int dotr_first_practice_enter(void) {
    CHECK(!claimed);
    if (ordinary && ++board_opens==1) return -EAGAIN;
    return 0;
}
int dotr_first_practice_leave(void) {
    CHECK(claimed);
    if (ordinary && ++board_closes==1) return -EAGAIN;
    claimed=0;
    return 0;
}
int dotr_practice_mode_poll(void) {
    CHECK(!busy && setup);
    if(claimed && ++model_polls==1) {
        if(!ordinary) slice_us += 12000;
        return -EAGAIN;
    }
    return 0;
}
int dotr_text_prepare_native_practice(void) {
    CHECK(claimed && model_polls==2 && !bgm_wait && bgm_requests==1);
    CHECK(texture_sets==(cooked_effects ? 0 : 1));
    return ++picture_polls==1 ? -EAGAIN : 0;
}
s32 SzText_LoadMerge(s32 set, s32 force) {
    static const int ordinary[] = {11, 12, 4, 1, 2, 3};
    if(claimed)
        CHECK(!cooked_effects && !texture_sets && set==12);
    else
        CHECK(texture_sets < sizeof ordinary / sizeof *ordinary && set==ordinary[texture_sets]);
    CHECK(force==(set==4));
    ++texture_sets;
    return 1;
}
s32 SzSound_StopBGM(s64 fade) { CHECK(fade==256); return 1; }
s32 SzSound_IsLoadingBGM(void) { return bgm_wait; }
s32 SzSound_PlayBGM(s32 id, s32 mode) {
    CHECK(id==expected_music && mode==1 && !busy && !picture_polls);
    ++bgm_requests;
    return 1;
}
void TkCamp_Term(void) {}
void ShFace_Term(void) {}
void SzDuel_Term(void) {}
void SzData_SetRoseFlag(s32 side) { CHECK(side==rose); }
void SzDuel_SetupDuel(s32 kind, s32 stage, s32 request, void *arg) {
    CHECK(kind==1 && stage==board_map && !arg && !claimed);
    CHECK((request==DOTR_SETUP_DUEL)==ordinary);
    CHECK(texture_sets==(request ? 0 : 2*legacy_pictures));
    claimed=ordinary || (request==DOTR_SETUP_FIRST_PRACTICE && !decline);
    ++setup;
}
void SzDuel_Init(s32 stage, s32 side, s32 fresh) {
    CHECK(stage==board_map && side==rose && fresh && setup==1);
    CHECK(texture_sets==legacy_pictures*(claimed ? !cooked_effects : 2));
}
static int destroyed, unpaused, duel_ticks;
s32 SzFade_Destroy(s32 slot) { CHECK(slot==1); ++destroyed; return 1; }
s32 SzFade_SetPauseFlag(s32 slot, s64 on) { CHECK(slot==1 && !on); ++unpaused; return 1; }
s32 SzFade_IsDoing(s32 incoming) { CHECK(incoming==1); return !destroyed; }
s32 SzSound_IsStandby(void) { return 0; }
void dotr_szmodel_advance_all(void) {}
void SzEffect_TrimModule(void) {}
s32 SzDuel_Act(void) { ++duel_ticks; return 0; }
static void board_transition(int replace, int request) {
    slice_us=0;
    texture_sets=bgm_requests=setup=picture_polls=model_polls=0;
    g[0x190]=1; /* request the duel music once phase 3 is ready */
    if(ordinary) {
        CHECK(g[0x220]==1 && g[0x221]==1 && g[0x1fb]==(board_map>=22));
    } else if(request) {
        static unsigned lesson;
        SzGame_SetMenuNum(3,0x20+lesson%3);
        SzGame_SetMenuNum(4,0x20+lesson%3);
        ++lesson;
        dotr_game_practice_transition(replace);
    } else
        SzGame_Push(1,0);
    SzGame_SetMode(1,!replace);
    CHECK(setup==1 && claimed==(ordinary || (request && !decline)));
    dotr_loading_layer_t layer;
    CHECK(dotr_game_cold_loading(&layer)==claimed);
    if(claimed) CHECK(layer.draw_atlas==(board_map<22));
    busy=1;
    SzGame_ModeAct();
    CHECK(!model_polls && !picture_polls && !bgm_requests);
    busy=0;
    SzGame_ModeAct();
    if(claimed && !ordinary) {
        CHECK(model_polls==1 && ((g[0x22c]>>4)&3)==3 && !bgm_requests);
        SzGame_ModeAct();
    }
    if(claimed) CHECK(model_polls==2);
    CHECK(((g[0x22c]>>4)&3)==2 && !picture_polls);
    g[0x22e] |= 0x20; /* displayControlFlags.enabled: wait for BGM */
    if(board_map>=22) CHECK(dotr_game_cold_loading(&layer)==1 && !layer.draw_atlas);
    bgm_wait=1;
    SzGame_ModeAct();
    CHECK(((g[0x22c]>>4)&3)==2 && !picture_polls);
    bgm_wait=0;
    if(claimed && legacy_pictures) {
        SzGame_ModeAct();
        CHECK(picture_polls==1 && ((g[0x22c]>>4)&3)==2);
    }
    SzGame_ModeAct();
    CHECK(((g[0x22c]>>4)&3)==1);
    if(board_map>=22) CHECK(!dotr_game_cold_loading(&layer));
    CHECK(picture_polls==(claimed ? 2*legacy_pictures : 0));
    CHECK(texture_sets==legacy_pictures*(claimed ? !cooked_effects : 6));
    CHECK(bgm_requests==1);
    const int lesson = claimed && !ordinary;
    if(lesson) CHECK(dotr_lesson_pair(SzDuel_GetPlayer(0), SzDuel_GetPlayer(1)));
    g[0x228]=0;
    duelState.s.step=0;
    destroyed=unpaused=duel_ticks=0;
    SzGame_ModeAct();
    CHECK(destroyed==lesson && unpaused==!lesson && duel_ticks==lesson);
    if(lesson) {
        for(unsigned phase=0;phase<=2;++phase) {
            duelState.s.step=phase;
            CHECK(dotr_game_cold_loading(&layer)==1 && !layer.draw_atlas);
        }
        duelState.s.step=0x15;
        for(int fade=128; fade>=0; fade-=4) {
            duelState.b[0xd3a]=fade;
            CHECK(dotr_game_cold_loading(&layer)==(fade==128));
        }
        duelState.s.step=0x18;
        CHECK(!dotr_game_cold_loading(&layer));
    }
}
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
static void ordinary_duels(void) {
    ordinary=1;
    /* The last saved map on controller 2 is a board, not terrain #55. */
    deck();
    g[0x1f2]=g[0x21f]=9;
    custom_opens=custom_leaves=custom_polls=0;
    expected_music=40;
    board_map=55;
    SzGame_SetMenuNum(1,board_map);
    dotr_game_push_duel(1);
    board_transition(0,0);
    CHECK(custom_leaves==2 && board_opens==2 && !custom_returns);
    SzGame_Pop();
    SzGame_SetMode(9,-1);
    CHECK(!claimed && board_closes==2 && custom_returns==1 && custom_opens==2);
    g[0x190]=0;
    SzGame_ModeAct();
    CHECK(custom_polls==2 && ((g[0x22c]>>4)&3)==2);

    const int tracks[22]={[0]=7,[1]=10,[19]=11,[20]=12,[21]=44};
    for (rose=0;rose<2;++rose) {
        for (int arena=0;arena<22;++arena) {
            deck();
            g[0x1f2]=g[0x21f]=11;
            board_map=SelectedBattleArena=arena;
            campaignState=rose;
            expected_music=tracks[arena] ? tracks[arena] : (rose ? 9 : 8);
            Taku_Camp_Set_Go_Duel();
            CHECK(SzGame_GetMenuNum(3+rose)==1100 && SzGame_GetMenuNum(4-rose)==1000+arena);
            board_transition(0,0);
            CHECK(SzDuel_GetPlayer(rose)==100 && SzDuel_GetPlayer(1-rose)==arena);
            CHECK(!dotr_first_practice_leave());
        }
    }
    ordinary=rose=board_map=0;
    expected_music=7;
    /* An unrelated plain push must still cancel a stale board request. */
    deck();
    g[0x1f2]=g[0x21f]=11;
    dotr_game_push_duel(0);
    board_transition(0,0);
}
#endif
static void loading_clock(int mode, int previous) {
    dotr_loading_layer_t layer, again;
    deck();
    g[0x1f2]=g[0x21f]=mode;
    g[0x21e]=previous;
    g[0x22c]=0x34; /* phase 3, positive pulse step */
    dotr_game_loading_sync(0);
    CHECK(!dotr_game_cold_loading(&layer)); /* disabled */
    g[0x22e]=0x10;
    for(unsigned i=0;i<=2800;i++) {
        dotr_game_loading_sync(0xfffffff0u + i*2);
        CHECK(dotr_game_cold_loading(&layer)==1 && layer.draw_atlas);
        CHECK(layer.prefix_cells==i%560 && layer.page==(i/560)%5);
        CHECK(layer.draw_previous==(i>=560) && layer.previous_page==(layer.page+4)%5);
        CHECK(layer.tile_alpha==(i<128 ? i : 128));
        CHECK(dotr_game_cold_loading(&again)==1 && !__builtin_memcmp(&layer,&again,sizeof layer));
        dotr_game_loading_advance();
    }
    dotr_game_loading_sync(0xfffffff0u+2*2820+1);
    CHECK(dotr_game_cold_loading(&layer)==1 && layer.prefix_cells==20);
    CHECK(g[0x229]==16);
    g[0x22c]&=~0x30;
    g[0x228]=128;
    for(unsigned fade=128;fade;fade-=4) {
        dotr_game_loading_sync(6000+(128-fade)*3);
        CHECK(dotr_game_cold_loading(&layer)==1 && layer.draw_atlas && layer.tile_alpha==fade);
        dotr_game_loading_advance();
    }
    CHECK(!dotr_game_cold_loading(&layer));
}
static void reels(void) {
    deck();
    g[0x1f2]=g[0x21f]=11;
    SzGame_Push(15,0);
    SzGame_SetMode(15,1);
    CHECK(slot_opens==2 && slot_init==1 && !texture_sets);
    busy=1;
    SzGame_ModeAct();
    CHECK(!slot_polls);
    busy=0;
    SzGame_ModeAct();
    CHECK(slot_polls==24 && ((g[0x22c]>>4)&3)==3);
    SzGame_ModeAct();
    CHECK(slot_polls==25 && ((g[0x22c]>>4)&3)==2 && !texture_sets);
}

static void trade(void) {
    deck();
    g[0x1f2]=g[0x21f]=11;
    SzGame_Push(8,0);
    SzGame_SetMode(8,1);
    CHECK(trade_opens==2 && trade_init==1 && !texture_sets);
    busy=1;
    SzGame_ModeAct();
    CHECK(!trade_polls);
    busy=0;
    SzGame_ModeAct();
    CHECK(trade_polls==1 && ((g[0x22c]>>4)&3)==3);
    busy=0;
    SzGame_ModeAct();
    CHECK(trade_polls==2 && ((g[0x22c]>>4)&3)==2);
    g[0x22e]|=0x20;
    bgm_wait=1;
    SzGame_ModeAct();
    CHECK(!trade_retire);
    bgm_wait=0;
    SzGame_ModeAct();
    CHECK(trade_retire==1 && ((g[0x22c]>>4)&3)==2);
    SzGame_ModeAct();
    CHECK(trade_retire==2 && ((g[0x22c]>>4)&3)==1 && !texture_sets);
}
static void editor(void) {
    dotr_loading_layer_t loading;
    deck();
    g[0x1f2]=g[0x21f]=9;
    SzGame_Push(13,2);
    SzGame_SetMode(13,1);
    CHECK(editor_opens==2 && editor_init==1 && !loads && !merges);
    CHECK(dotr_game_cold_loading(&loading)==1 && !loading.draw_atlas);
    busy=1;
    SzGame_ModeAct();
    CHECK(!editor_polls);
    busy=0;
    SzGame_ModeAct();
    CHECK(editor_polls==2 && ((g[0x22c]>>4)&3)==2);
    CHECK(!dotr_game_cold_loading(&loading));
    SzGame_Pop();
    SzGame_SetMode(9,-1);
    CHECK(editor_leaves==2 && SzGame_GetMode(1)==9 && !loads && !merges);
    CHECK(custom_opens==2 && custom_leaves==2);
    CHECK(dotr_game_cold_loading(&loading)==1 && !loading.draw_atlas);
    SzGame_ModeAct();
    CHECK(custom_polls==2 && !dotr_game_cold_loading(&loading));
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
    CHECK(pumps==2 && polls==2 && draws==41 && ((g[0x22c]>>4)&3)==2);
    CHECK(dotr_game_boot_dialogs(&empty)<0);
}
int main(void) {
    int reason=setjmp(stop);
    if(reason) {
        CHECK(reason==1 && left==2 && !draws && !loads && !merges && !resumes);
        return viewer_transition_result();
    }
    loading_clock(11,10);
    loading_clock(6,11);
    editor();
    reels();
    trade();
    deck();
    g[0x1f2]=g[0x21f]=11;
    board_transition(0,1);
    board_transition(1,1);
    board_transition(1,1);
    decline=1;
    board_transition(1,1);
    deck();
    g[0x1f2]=g[0x21f]=11;
    board_transition(0,0);
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    decline=0;
    ordinary_duels();
#endif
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
    CHECK(pumps==4 && resumes==2 && resets==1 && !merges && !loads && sound==1);
    CHECK(g[0x222]==1 && SzGame_GetMode(1)==6);
    dotr_card_popups_t blank;
    busy=1;
    SzGame_ModeAct();
    CHECK(!deck_polls && !dotr_game_boot_dialogs(&blank) && !blank.count);
    busy=0;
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
