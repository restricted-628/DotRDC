#include "resident.h"
#include "loading_screen.h"
#include "practice.h"
#include "tutorial.h"
#include "profile.h"
#include "opening.h"
#include "campaign_scene.h"
#include "dialogue.h"
#include "campaign_map.h"
#include "custom_duel.h"
#include "campaign_deck.h"
#include <stdio.h>
#define CHECK(x) do { if(!(x)) { printf("DOTR TEST FAIL line=%d: %s\n", __LINE__, #x); return 1; } } while(0)
static void frames(unsigned count, unsigned buttons) { while(count--) dotr_frame(buttons); }
static void tap(unsigned buttons) { dotr_frame(buttons); dotr_frame(0); }
static void map_frames(unsigned count) {
    while(count--) {
        dotr_frame(0);
        /* Explicit presenter stand-in for host and pre-PVR startup checks. */
        campaign_map_frame_submitted(campaign_map_frame_token());
    }
}

static int settled(int mode) {
    return SzGame_GetMode(0) == mode && SzGame_GetMode(1) == mode
        && gameState.field_22c.field_4 == 1 && (u8)gameState.field_228 == 0
        && !SzFade_IsDoing(0);
}
static int settle(int mode) {
    for(unsigned i = 0; i < 400; ++i) {
        if(settled(mode)) return 1;
        dotr_frame(0);
    }
    return 0;
}

static int fade_test(void) {
    SzFade_Init();
    CHECK(SzFade_GetRestCount(-1) == -1 && SzFade_GetRestCount(2) == -1);
    CHECK(!SzFade_IsDoing(0));
    CHECK(SzFade_Entry(0, 1, 1, 0, 4, NULL) == 1);
    CHECK(SzFade_Entry(0, 0, 1, 0, 90, NULL) == 0); /* Active slot is owned. */
    CHECK(SzFade_GetRestCount(0) == 4);
    CHECK(SzFade_SetPauseFlag(0, 1) == 1);
    for(int i = 0; i < 8; ++i) SzFade_DispAll();
    CHECK(SzFade_GetRestCount(0) == 4); /* Paused fades still draw. */
    CHECK(SzFade_SetPauseFlag(0, 0) == 1);
    for(int i = 0; i < 4; ++i) SzFade_DispAll();
    CHECK(SzFade_GetRestCount(0) == 0 && !SzFade_IsDoing(1) && SzFade_IsDoing(0));
    SzFade_DispAll();
    CHECK(SzFade_GetRestCount(0) == 0); /* A completed fade holds until killed. */
    CHECK(SzFade_SetKillFlag(0) == 1);
    SzFade_DispAll();
    CHECK(SzFade_GetRestCount(0) == -1);
    const u8 color[] = {20, 40, 60, 128};
    CHECK(SzFade_Entry(1, 0, 2, 0, 3, (void *)color) == 1);
    CHECK(fadeSlots[1].pad0[0] == 20 && fadeSlots[1].pad0[2] == 60);
    SzFade_DispAll();
    CHECK(SzFade_GetRestCount(1) == 1);
    SzFade_DispAll();
    CHECK(SzFade_GetRestCount(1) == 0); /* Final step clamps. */
    CHECK(SzFade_Destroy(1) == 1 && !SzFade_IsDoing(0));
    return 0;
}

#ifndef __DREAMCAST__
static int practice_entry_fade_test(void) {
    extern unsigned test_fade_alpha(void);
    dotr_boot();CHECK(settle(DOTR_TITLE));
    practice_request();SzGame_Push(DOTR_DUEL,0);
    for(unsigned i=0;i<200&&SzGame_GetMode(0)!=DOTR_DUEL;++i)dotr_frame(0);
    CHECK(SzGame_GetMode(0)==DOTR_DUEL&&SzFade_GetRestCount(1)==60);
    CHECK(test_fade_alpha()==128&&practice_state()->frame==0);
    CHECK(tutorial_state()->entry_pending&&tutorial_state()->camera.current.polar[0]==50.0f);
    for(unsigned i=0;i<200&&(gameState.field_22c.field_4>1||(u8)gameState.field_228);++i) {
        dotr_frame(0);CHECK(test_fade_alpha()==128&&practice_state()->frame==0);
    }
    CHECK(gameState.field_22c.field_4==1&&(u8)gameState.field_228==0);
    for(unsigned i=0;i<=60;++i) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(0);CHECK(test_fade_alpha()==128*(60-i)/60);
        if(i<60)CHECK(practice_state()->frame==0&&tutorial_state()->entry_pending);
    }
    const tutorial_state_t *entry=tutorial_state();
    CHECK(practice_state()->frame>0&&!entry->entry_pending&&entry->turn_camera);
    CHECK(entry->camera.elapsed==1&&entry->entry_fade==128);
    CHECK(entry->camera.from.target[2]==0&&entry->camera.from.polar[0]==50.0f);
    CHECK(entry->camera.from.polar[2]==1.5706217288970947f);
    CHECK(entry->camera.to.target[1]==40&&entry->camera.to.target[2]==150);
    CHECK(entry->camera.to.polar[0]==200&&entry->camera.to.polar[2]==0x2000*PRACTICE_ANGLE);
    for(unsigned i=1;i<=32;++i) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(DOTR_CONFIRM);
        CHECK(entry->camera.elapsed==(i<32?i+1:32)&&entry->entry_fade==128-i*4&&entry->turn_camera==(i<32));
        CHECK(tutorial_step()==0&&!entry->message_open&&entry->hud.slide==128);
    }
    tutorial_frame_submitted(tutorial_frame_token());dotr_frame(0);
    CHECK(tutorial_step()==2);
    puts("DOTR PRACTICE ENTRY PASS loading_under_black=1 mode_fade_updates=60 turn_camera_updates=32 duel_fade_updates=32 script_waits_for_camera=1");
    return 0;
}
#endif
int dotr_selftest(void) {
    CHECK(dotr_profile_selftest() == 0);
    CHECK(fade_test() == 0);
    CHECK(opening_selftest() == 0);
    CHECK(campaign_selftest() == 0);
    CHECK(dialogue_selftest() == 0);
#ifndef __DREAMCAST__
    CHECK(practice_entry_fade_test()==0);
#endif
#ifndef __DREAMCAST__
    extern unsigned test_music_requests(void);
    dotr_boot();practice_request();unsigned music_before=test_music_requests();
    SzGame_SetMode(DOTR_DUEL,0);
    CHECK(test_music_requests()==music_before); /* initialization cannot start it */
    SzGame_ModeAct();CHECK(gameState.field_22c.field_4==3&&test_music_requests()==music_before);
    Main_Draw();SzGame_ModeAct();CHECK(gameState.field_22c.field_4==2&&test_music_requests()==music_before+1);
#endif
    dotr_boot();
    CHECK(dotr_status().mode == DOTR_MEMCHECK && modeIndex == 0);
    /* ModeInit cannot start BGM until the native renderer has retired assets. */
#ifndef __DREAMCAST__
    extern unsigned test_music_requests(void);
    unsigned requests=test_music_requests();
    SzGame_ModeAct();CHECK(gameState.field_22c.field_4==3&&test_music_requests()==requests);
    Main_Draw();SzGame_ModeAct();CHECK(gameState.field_22c.field_4==2);
#endif
    /* Original loading UI runs without advancing the resident/game loop. */
    gameState.field_22e.field_4=1;
    gameState.field_22c.field_4=3;gameState.field_22c.field_2=1;
    gameState.field_00c=0;gameState.field_229=0;gameState.field_228=0;
    int fade_rest=SzFade_GetRestCount(1);
    for(unsigned i=0;i<128;++i) {
        CHECK(dotr_loading_active());
        CHECK((u8)gameState.field_229==loading_pulse(i));
        dotr_loading_draw();
        CHECK(gameState.field_22c.field_4==3&&gameState.field_00c==(int)i+1);
        CHECK(SzFade_GetRestCount(1)==fade_rest);
    }
    gameState.field_22c.field_4=2;gameState.field_228=(s8)128;
    for(unsigned i=0;i<64;++i)dotr_loading_pump();
    CHECK((u8)gameState.field_228==128&&gameState.field_22c.field_4==2);
    for(unsigned i=0;i<32;++i) {CHECK(dotr_loading_active());dotr_loading_draw();}
    CHECK(!dotr_loading_active()&&(u8)gameState.field_228==0);
    dotr_boot();
    CHECK(SzGame_GetMode(-1) == -3 && gameState.field_190 == 99);
    CHECK(SzData_GetOption(0, 0) == 0 && SzData_GetOption(0, 1) == 0 && SzData_GetOption(0, 2) == 1);
    CHECK(SzGame_GetStabilizer() == 1 && FrameSpeed == 1);
    dotr_set_provider_busy(true, true);
    frames(120, DOTR_START);
    CHECK(gameState.field_22c.field_4 == 3 && SzFade_GetRestCount(1) == 90);
    CHECK(SzGame_GetMode(0) == DOTR_MEMCHECK);
    dotr_set_provider_busy(false, true);
    dotr_frame(0);
    frames(120, 0);
    CHECK(gameState.field_22c.field_4 == 2 && SzFade_GetRestCount(1) == 90);
    dotr_set_provider_busy(false, false);
    CHECK(settle(DOTR_TITLE));
    CHECK(dotr_status().prompt && dotr_status().prompt_alpha < 128);
    /* Start pressed during the prompt fade does not prematurely open the menu. */
    tap(DOTR_START);
    CHECK(dotr_status().prompt);
    frames(32, 0);
    CHECK(dotr_status().prompt_alpha == 128);
    tap(DOTR_CONFIRM);
    CHECK(dotr_status().prompt); /* Retail prompt specifically requires Start. */
    tap(DOTR_START);
    CHECK(!dotr_status().prompt);
    frames(32, 0);
    CHECK(dotr_status().menu_alpha == 128);
    tap(DOTR_UP);
    CHECK(dotr_status().selected == 3);
    tap(DOTR_DOWN);
    CHECK(dotr_status().selected == 0);
    tap(DOTR_DOWN);
    CHECK(dotr_status().selected == 1);
    tap(DOTR_CONFIRM);
    CHECK(dotr_status().memory_job == 0 && dotr_status().unavailable);
    frames(90, 0);
    CHECK(dotr_status().mode == DOTR_TITLE && dotr_status().memory_job == 0);
    tap(DOTR_CANCEL);
    CHECK(dotr_status().memory_job == -1 && !dotr_status().unavailable);
    tap(DOTR_DOWN);
    tap(DOTR_CONFIRM);
    CHECK(dotr_status().memory_job == 3); /* Custom duel: actual memory job. */
    tap(DOTR_CANCEL);
    tap(DOTR_DOWN);
    tap(DOTR_CONFIRM);
    CHECK(dotr_status().memory_job == 4); /* Trade. */
    tap(DOTR_CANCEL);
    tap(DOTR_DOWN);
    CHECK(dotr_status().selected == 0);
    tap(DOTR_CONFIRM);
    CHECK(dotr_status().requested_mode == DOTR_CAMPAIGN);
    CHECK(gameState.field_164 == 0);
    CHECK(SzData_GetOption(0, 0) == 1 && SzData_GetOption(0, 1) == 1 && SzData_GetOption(0, 2) == 1);
    CHECK(settle(DOTR_CAMPAIGN));
    CHECK(modeIndex == 1 && SzGame_GetMode(-1) == DOTR_TITLE);
    CHECK(!dotr_status().unavailable);
    frames(90, 0);
    CHECK(opening_state()->talkPage == 1 && opening_state()->talkStep == 4);
    tap(DOTR_CANCEL);
    tap(DOTR_START);
    CHECK(SzGame_GetMode(0)==DOTR_CAMPAIGN && opening_state()->talkPage==1 && opening_state()->talkStep==4);
    SzGame_Pop();
    CHECK(SzGame_GetMode(0) == -2 && SzGame_GetMode(1) == DOTR_CAMPAIGN);
    CHECK(settle(DOTR_TITLE));
    /* Title's mode value becomes 2 after its first init: re-entry keeps menu. */
    CHECK(modeIndex == 0 && !dotr_status().prompt && dotr_status().selected == 0);
    frames(31, DOTR_DOWN);
    CHECK(dotr_status().selected == 3); /* Initial press, repeat at 24 and 30. */
    CHECK(SzGame_GetFrameCount() == (s32)dotr_status().frames);
    CHECK(SzGame_GetFrameSpeed() == 1);
    dotr_frame(0);
    /* A nonzero push param preserves the prior title on pop. */
    gameState.field_160 = 0; /* Would reset the prompt if ModeInit were called. */
    SzGame_Push(DOTR_CAMPAIGN, 2);
    CHECK(settle(DOTR_CAMPAIGN));
    bool saw_descent=false,saw_arrival=false;
    for(unsigned f=0;f<5000 && dialogue_state()->phase!=DIALOGUE_NAME;++f) {
        /* Event10020 ->10040 is an in-mode handoff, never a loading screen. */
        CHECK(!dotr_loading_active()&&SzGame_GetMode(0)==DOTR_CAMPAIGN);
        saw_descent|=campaign_scene()->step>=3&&campaign_scene()->step<=6;
        saw_arrival|=campaign_scene()->scene==10040&&campaign_scene()->step>=7;
        if((!opening_state()->complete && opening_state()->talkStep==4)
           || (dialogue_state()->phase==DIALOGUE_TALK && dialogue_state()->talkStep==4))tap(DOTR_CONFIRM);
        else dotr_frame(0);
    }
    CHECK(saw_descent&&saw_arrival&&!dotr_loading_active());
    puts("DOTR CLOUD HANDOFF PASS descent_and_arrival=1 loading_gate_never_reopened=1 same_campaign_mode=1");
    CHECK(dialogue_state()->phase==DIALOGUE_NAME);
    tap(DOTR_CANCEL);CHECK(SzGame_GetMode(0)==DOTR_CAMPAIGN);
    tap(DOTR_CONFIRM);frames(5,0);CHECK(dialogue_state()->length==1);
    tap(DOTR_CANCEL);CHECK(dialogue_state()->length==0 && SzGame_GetMode(0)==DOTR_CAMPAIGN);
    tap(DOTR_CONFIRM);frames(5,0);tap(DOTR_START);
    CHECK(dialogue_state()->phase==DIALOGUE_CLOSE_NAME);
    frames(33,0);CHECK(dialogue_state()->scene==10041);
    for(unsigned f=0;f<250&&dialogue_state()->talkStep!=4;++f)dotr_frame(0);
    CHECK(dialogue_state()->talkStep==4);
    tap(DOTR_CANCEL);
    tap(DOTR_START);
    CHECK(SzGame_GetMode(0)==DOTR_CAMPAIGN && dialogue_state()->talkPage==1 && dialogue_state()->talkStep==4);
    SzGame_Pop();
    CHECK(settle(DOTR_TITLE));
    CHECK(!dotr_status().prompt && dotr_status().selected == 3 && dotr_status().menu_alpha == 128);
    /* Normal executable entry through York: no direct mutation of dialogue,
     * map, route or deck state. Verify B belongs to selection until canceled,
     * then uses the recovered title-stack/fade path. */
    SzGame_Push(DOTR_CAMPAIGN,2);CHECK(settle(DOTR_CAMPAIGN));
    for(unsigned f=0;f<25000 && !campaign_map_state()->active;++f) {
        const dialogue_state_t *w=dialogue_state();
        if(!opening_state()->complete) {
            if(opening_state()->talkStep==4)tap(DOTR_CONFIRM);else dotr_frame(0);
        } else if(w->phase==DIALOGUE_TALK && w->talkStep==4)tap(DOTR_CONFIRM);
        else if(w->phase==DIALOGUE_NAME) {
            if(w->length)tap(DOTR_START);else {tap(DOTR_CONFIRM);frames(5,0);}
        } else if(w->phase==DIALOGUE_PRACTICE) {
            if(w->window_open<100||w->window_closing)dotr_frame(0);
            else {
                tap(DOTR_CANCEL);CHECK(w->phase==DIALOGUE_PRACTICE&&SzGame_GetMode(0)==DOTR_CAMPAIGN);
                dotr_frame(DOTR_DOWN);dotr_frame(DOTR_DOWN|DOTR_START);
                CHECK(w->choice==1&&!w->window_closing);
                dotr_frame(0);tap(DOTR_START);
            }
        }
        else if(w->phase==DIALOGUE_DECK) {
            tap(DOTR_CANCEL);CHECK(SzGame_GetMode(0)==DOTR_CAMPAIGN);tap(DOTR_START);
        }
        else if(w->phase==DIALOGUE_FACTION) {
            tap(DOTR_CANCEL);CHECK(w->phase==DIALOGUE_FACTION&&SzGame_GetMode(0)==DOTR_CAMPAIGN);
            dotr_frame(DOTR_UP);dotr_frame(DOTR_UP|DOTR_START);
            CHECK(w->choice==0&&!w->route_selected);
            dotr_frame(0);tap(DOTR_START);
        }
        else if(w->phase==DIALOGUE_DEPART) {
            tap(DOTR_CANCEL|DOTR_START);CHECK(SzGame_GetMode(0)==DOTR_CAMPAIGN);
        }
        else dotr_frame(0);
    }
    CHECK(campaign_map_state()->active && campaign_map_state()->campaign && dialogue_state()->deck_applied);
    CHECK(dialogue_state()->faction==1 && dialogue_state()->route_entry==2 && modeIndex==1);
    map_frames(300);CHECK(campaign_map_state()->window_presented);
    tap(DOTR_CONFIRM);CHECK(campaign_map_owns_cancel());
    tap(DOTR_CANCEL);CHECK(SzGame_GetMode(0)==DOTR_CAMPAIGN && modeIndex==1 && !campaign_map_owns_cancel());
    map_frames(20);tap(DOTR_CONFIRM);map_frames(100);
    CHECK(campaign_map_state()->flow.phase==CAMPAIGN_FLOW_EVENT);
    tap(DOTR_CANCEL);tap(DOTR_START);
    CHECK(campaign_map_state()->flow.phase==CAMPAIGN_FLOW_EVENT&&SzGame_GetMode(0)==DOTR_CAMPAIGN);
    for(unsigned f=0;f<500&&campaign_map_state()->flow.phase==CAMPAIGN_FLOW_EVENT;++f) {
        const dialogue_state_t *w=dialogue_state();
        if(w->phase==DIALOGUE_TALK&&w->talkStep==4)tap(DOTR_CONFIRM);
        else dotr_frame(0);
        if(campaign_map_state()->flow.phase==CAMPAIGN_FLOW_EVENT)
            campaign_map_frame_submitted(campaign_map_frame_token());
    }
    CHECK(campaign_map_state()->flow.phase==CAMPAIGN_FLOW_ENCOUNTER_READY);
    CHECK(SzGame_GetMode(0)==DOTR_CAMPAIGN && modeIndex==1);
    tap(DOTR_CANCEL);CHECK(SzGame_GetMode(0)==DOTR_CAMPAIGN && !campaign_map_owns_cancel());
    tap(DOTR_CANCEL);CHECK(settle(DOTR_TITLE));
    CHECK(modeIndex==0 && !campaign_map_state()->active && !dotr_status().prompt && dotr_status().selected==3);
    puts("DOTR YORK LIFECYCLE TEST PASS: normal campaign entry, selection cancel, encounter boundary and title return");
    tap(DOTR_UP);CHECK(dotr_status().selected==2);
    tap(DOTR_CONFIRM);CHECK(settle(DOTR_CUSTOM));
    const custom_duel_t *custom=custom_duel_state();
    for(unsigned master=0;master<CUSTOM_MASTER_COUNT;++master) {
        CHECK(custom->master==master);
        int deck=SzData_GetCurrentDeck(0),leader=SzData_GetLeader(0,deck);
        tap(DOTR_START);CHECK(settle(DOTR_DUEL)&&practice_state()->origin==CUSTOM_MATCH);
        const practice_state_t *p=practice_state();
        CHECK(p->master==master&&p->stage==22&&p->leader[0]==(unsigned)leader);
        CHECK(p->leader[1]==(master?((unsigned)SzData_GetConstDeck(47+master,0)&4095):(unsigned)leader));
        CHECK(SzDuel_GetPlayer(1)==(int)(22+master));
        for(unsigned i=0;i<40;++i) {
            CHECK(p->deck[1][i]==(unsigned)(master?SzData_GetConstDeck(47+master,i+1):SzData_GetCardNo(0,deck,i)));
            if(master&&p->deck[1][i]<683)CHECK(tutorial_has_model(p->deck[1][i]));
        }
        if(master)CHECK(tutorial_has_model(p->leader[1]));
        SzDuel_CalcLP(0,DUEL_CALC_SET,0);
        for(unsigned i=0;i<280&&SzGame_GetMode(0)==DOTR_DUEL;++i) {
            tutorial_frame_submitted(tutorial_frame_token());
            dotr_frame(i%2?DOTR_CONFIRM:0);
        }
        CHECK(settle(DOTR_CUSTOM)&&custom->master==master);
        CHECK(SzData_GetLeader(0,deck)==leader&&campaign_deck_reincarnation_count()==master+1);
        tap(DOTR_RIGHT);
    }
    tap(DOTR_CANCEL);CHECK(settle(DOTR_TITLE)&&modeIndex==0);
    puts("DOTR CUSTOM DUEL PASS all four Deck Masters, deck source, results and selector return");
    /* Stack limits: no underflow, no ninth entry, and previous-mode lookup. */
    SzGame_Pop();
    CHECK(SzGame_GetMode(0) == DOTR_TITLE && modeIndex == 0);
    for(int depth = 1; depth < 8; ++depth) {
        SzGame_Push(DOTR_CAMPAIGN, 2);
        CHECK(settle(DOTR_CAMPAIGN));
        CHECK(modeIndex == depth);
    }
    SzGame_Push(DOTR_TITLE, 0);
    CHECK(SzGame_GetMode(0) == DOTR_CAMPAIGN && modeIndex == 7 && !SzFade_IsDoing(0));
    for(int depth = 6; depth >= 0; --depth) {
        SzGame_Pop();
        CHECK(settle(depth == 0 ? DOTR_TITLE : DOTR_CAMPAIGN));
        CHECK(modeIndex == depth);
    }
    SzGame_Goto(DOTR_TITLE, -1);
    CHECK(gameState.bytes_1f9[0] == 0 && settle(DOTR_TITLE));
    CHECK(modeIndex == 0 && dotr_status().prompt);
    CHECK(SzGame_GetFrameCount() == (s32)dotr_status().frames);
    puts("DOTR LIFECYCLE TEST PASS: recovered initialization, stack bounds, preserved modes, loading gates and two-slot fades");
    puts("DOTR RESIDENT TEST PASS: recovered frame/title logic, routing, fades, input, pending jobs");
    return 0;
}
