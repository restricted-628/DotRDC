/* Campaign practice owns temporary profiles until its recovered mode pops. */
#include "practice.h"
#include "profile.h"
#include "campaign_deck.h"
#include "campaign_map.h"
#include "dialogue.h"
#include "tutorial.h"
#include "duel_ui.h"
#include "custom_duel.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>
static practice_state_t state;
static u8 *saved_profiles;
static int saved_menu[4];
static int saved_abilities;
static u8 saved_side;
static unsigned animation_elapsed=33334,animation_phase,logic_phase,pending_keys;
static bool live_duel(void) {return state.origin==CAMPAIGN_MATCH||state.origin==CUSTOM_MATCH;}
void practice_elapsed(unsigned microseconds) {animation_elapsed=microseconds>100000?100000:microseconds;}
const practice_state_t *practice_state(void) {return &state;}
void practice_request(void) {
    assert(!state.active);
    state.lesson=0;state.origin=PRACTICE_INTRO;state.requested=true;
}
static bool request_single_lesson(unsigned lesson,practice_origin_t origin) {
    if(state.active||state.requested||lesson>=PRACTICE_LESSONS)return false;
    state.lesson=lesson;state.origin=origin;state.requested=true;
    return true;
}
bool practice_request_lesson(unsigned lesson) {return request_single_lesson(lesson,PRACTICE_STANDALONE);}
bool practice_request_help(unsigned lesson) {return request_single_lesson(lesson,PRACTICE_HELP);}
bool campaign_duel_available(const campaign_encounter_t *encounter) {
    return encounter&&encounter->side<2&&campaign_duelist_name(encounter->stage);
}
bool practice_request_campaign(const campaign_encounter_t *encounter) {
    if(state.active||state.requested||!campaign_duel_available(encounter)||
       !campaign_deck_ready(SzData_GetData(0),campaign_deck_active(SzData_GetData(0))))return false;
    state.origin=CAMPAIGN_MATCH;state.lesson=0;
    state.arena=encounter->arena;state.stage=encounter->stage;state.campaign_side=encounter->side;
    state.requested=true;
    return true;
}
bool practice_request_custom(unsigned master,unsigned field,unsigned life,unsigned charge,bool abilities) {
    if(state.active||state.requested||master>=CUSTOM_MASTER_COUNT||field<22||field>=DUEL_RETAIL_MAPS||
       life<1||life>9999||charge<1||charge>12||
       !campaign_deck_ready(SzData_GetData(0),campaign_deck_active(SzData_GetData(0))))return false;
    state.origin=CUSTOM_MATCH;state.lesson=0;state.stage=field;state.arena=0;
    state.master=master;state.custom_life=life;state.custom_charge=charge;
    state.custom_abilities=abilities;state.requested=true;
    return true;
}
void practice_shutdown(void) {
    if(saved_profiles) {
        if(live_duel()&&state.active) {
            memcpy(dotr_profiles[1],saved_profiles+sizeof(dotr_profiles[0]),sizeof(dotr_profiles[1]));
        } else memcpy(dotr_profiles,saved_profiles,sizeof(dotr_profiles));
        free(saved_profiles);saved_profiles=NULL;
        profileZeroSide=saved_side;
        for(unsigned i=0;i<4;++i)SzGame_SetMenuNum(i+1,saved_menu[i]);
        SzGame_SetMenuNum(28,saved_abilities);
    }
    state.returning=state.active&&state.origin!=PRACTICE_STANDALONE&&state.origin!=CUSTOM_MATCH;
    state.active=false;state.requested=false;state.advancing=false;
    state.grave=false;state.inspect=false;state.scripted_grave=false;
}
void practice_reset(void) {practice_shutdown();memset(&state,0,sizeof(state));}
/* A same-mode Goto ends the old duel but retains the campaign backup. */
void practice_mode_leave(void) {
    if (!state.advancing) practice_shutdown();
}

bool practice_advance(void) {
    if (!state.active || !tutorial_state()->complete) return false;
    if (state.origin!=PRACTICE_INTRO || state.lesson+1==PRACTICE_CAMPAIGN_LESSONS) {
        SzGame_Pop();
    } else {
        state.advancing = true;
        state.requested = true;
        SzGame_Goto(DOTR_DUEL, 0);
    }
    return true;
}

bool practice_init(void) {
    if (!state.requested || state.advancing != (saved_profiles != NULL)) return false;
    unsigned lesson = state.lesson + state.advancing;
    if (lesson >= (state.origin==PRACTICE_INTRO?PRACTICE_CAMPAIGN_LESSONS:PRACTICE_LESSONS)) return false;
    if (!saved_profiles) {
        saved_profiles = malloc(sizeof(dotr_profiles));
        if (!saved_profiles) return false;
        memcpy(saved_profiles, dotr_profiles, sizeof(dotr_profiles));
        saved_side = profileZeroSide;
        for (unsigned i = 0; i < 4; ++i) saved_menu[i] = SzGame_GetMenuNum(i + 1);
        saved_abilities=SzGame_GetMenuNum(28);
    }
    SzData_SetRoseFlag(0);
    unsigned options[3];
    for(unsigned i=0;i<3;++i)options[i]=SzData_GetOption(0,i);
    bool live=live_duel(),custom=state.origin==CUSTOM_MATCH;
    unsigned stage=live?state.stage:0;
    const unsigned players[] = {live?1100:32+lesson,custom?1022+state.master:live?1000+stage:32+lesson};
    const u16 life[]={state.custom_life,state.custom_life<4000?4000:state.custom_life};
    const u8 charge[]={state.custom_charge,state.custom_charge<3?3:state.custom_charge};
    SzGame_SetMenuNum(1, stage);
    SzGame_SetMenuNum(2, 0);
    for (unsigned side = 0; side < 2; ++side) {
        SzGame_SetMenuNum(3 + side, players[side]);
        if(custom&&side) {
            if(state.master==CUSTOM_MASTER_K)memcpy(dotr_profiles[1],dotr_profiles[0],sizeof(dotr_profiles[0]));
            else SzData_SetupFromConstDeck(side,47+state.master);
        } else if(!custom&&(!live||side))SzData_SetupFromConstDeck(side,live?stage+26:17+2*lesson+side);
        if(state.origin==PRACTICE_HELP||(live&&side))
            for(unsigned i=0;i<3;++i)SzData_SetOption(side,i,options[i]);
    }
    if(live)SzGame_SetMenuNum(28,custom&&!state.custom_abilities?2:3);
    duel_setup_t setup;
    if(!duel_setup_profiles(&setup,stage,0,players,custom?life:NULL,custom?charge:NULL)) {
        practice_shutdown();
        return false;
    }
    /* Retail York puts the human in slot 1. Rotate through that viewpoint
     * while keeping the native human profile and leader in slot 0. */
    if(state.origin==CAMPAIGN_MATCH&&state.campaign_side) {
        for(unsigned i=0;i<DUEL_BOARD_CELLS/2;++i) {
            unsigned opposite=DUEL_BOARD_CELLS-1-i;
            u8 terrain=setup.terrain[i];
            setup.terrain[i]=setup.terrain[opposite];setup.terrain[opposite]=terrain;
        }
    }
    if(!(live?tutorial_start_campaign(&setup):tutorial_start(lesson,&setup))) {
        practice_shutdown();
        return false;
    }
    for(unsigned side=0;side<2;++side) {
        state.leader[side]=setup.leader[side];
        state.life[side]=setup.life[side];
        for (unsigned slot = 0; slot < 40; ++slot) state.deck[side][slot] = setup.deck[side][slot];
    }
    for (unsigned cell = 0; cell < DUEL_BOARD_CELLS; ++cell) state.terrain[cell] = setup.terrain[cell];
    state.lesson=lesson;state.advancing=false;
    state.active=true;state.requested=false;state.returning=false;state.cursor_x=3;state.cursor_z=6;state.zoom=0;state.focus=0;state.frame=0;
    animation_phase=logic_phase=pending_keys=0;
    /* SzGame_ModeAct starts BGM after scene assets are ready. */
    state.inspect=false;state.grave=false;state.scripted_grave=false;
    platform_event(live?"CAMPAIGN_DUEL_ARENA":"PRACTICE_LESSON",live?state.arena:32+lesson);
    if(live)platform_event("CAMPAIGN_DUEL_STAGE",stage);
    platform_event(live?"CAMPAIGN_DUEL_LEADER_0":"PRACTICE_LEADER_0",state.leader[0]);
    platform_event(live?"CAMPAIGN_DUEL_LEADER_1":"PRACTICE_LEADER_1",state.leader[1]);
    return true;
}
/* Retail 0x2b enumerates up to 120 slots, omitting CARD_NONE. Keep the
 * original insertion order and never consume or resurrect a browsed card. */
unsigned practice_grave_card(unsigned side,unsigned index) {
    if(side>1)return CARD_NONE;
    for(unsigned slot=0;slot<120;++slot) {
        int card=SzDuel_InqGrave(side,slot);
        if(card>=0&&card!=CARD_NONE) {if(!index--)return (unsigned)card;}
    }
    return CARD_NONE;
}
static void inspect_open(void) {
    const tutorial_state_t *t=tutorial_state();
    state.inspect=true;state.inspect_page=0;
    state.inspect_from_hand=!state.grave&&tutorial_control_has_hand(t->control);
    state.inspect_hand_slot=t->hand_slot;
    SzSound_PlaySE(0,16);
}
static void inspect_act(unsigned pressed) {
    if(pressed&(DOTR_CANCEL|DOTR_INSPECT)) {state.inspect=false;SzSound_PlaySE(0,17);return;}
    /* Inspection is read-only. In particular, hand browsing must not change
     * the slot or board position owned by the recovered lesson script. */
    if(duel_ui_state().hidden)return;
    if(pressed&(DOTR_UP|DOTR_DOWN)) {
        state.inspect_page=(state.inspect_page+((pressed&DOTR_UP)?3:1))%4;
        SzSound_PlaySE(0,19);
    } else if(state.inspect_from_hand&&(pressed&(DOTR_LEFT|DOTR_RIGHT))) {
        unsigned count=SzDuel_GetHandCount(SzDuel_GetTurnOwner());
        if(count>1) {
            state.inspect_hand_slot=(state.inspect_hand_slot+((pressed&DOTR_LEFT)?count-1:1))%count;
            SzSound_PlaySE(0,19);
        }
    }
}
static void grave_act(unsigned pressed) {
    unsigned side=state.grave_side,count=SzDuel_GetGraveCount(side);
    unsigned *start=&state.grave_start[side],*cursor=&state.grave_cursor[side];
    if(pressed&(DOTR_CANCEL|DOTR_GRAVE)) {state.grave=false;state.inspect=false;SzSound_PlaySE(0,5);return;}
    if(pressed&DOTR_INSPECT) {
        if(practice_grave_card(side,*start+*cursor)!=CARD_NONE)inspect_open();
        else SzSound_PlaySE(0,6);
        return;
    }
    unsigned old_start=*start,old_cursor=*cursor,old_side=side;
    if(pressed&(DOTR_LEFT|DOTR_RIGHT)) {
        state.grave_side=(pressed&DOTR_LEFT)?0:1;
        unsigned n=SzDuel_GetGraveCount(state.grave_side);
        unsigned limit=n?n-1:0;if(limit>4)limit=4;
        state.grave_cursor[state.grave_side]=*cursor<limit?*cursor:limit;
    } else if(pressed&(DOTR_ATTACK|DOTR_DEFENSE)) {
        unsigned limit=count>5?count-5:0;
        if(pressed&DOTR_ATTACK)*start=*start>5?*start-5:0;
        else *start=*start+5<limit?*start+5:limit;
    } else if((pressed&DOTR_UP)&&count) {
        if(*cursor)--*cursor;else if(*start)--*start;
    } else if((pressed&DOTR_DOWN)&&count) {
        if(*cursor<4&&*cursor+1<count)++*cursor;
        else if(*start+5<count)++*start;
    }
    if(old_start!=*start||old_cursor!=*cursor||old_side!=state.grave_side)SzSound_PlaySE(0,3);
}
static void grave_open(bool scripted) {
    state.grave=true;state.inspect=false;state.grave_side=SzDuel_GetTurnOwner();
    state.scripted_grave=scripted;
    memset(state.grave_start,0,sizeof(state.grave_start));memset(state.grave_cursor,0,sizeof(state.grave_cursor));
    SzSound_PlaySE(0,4);
}
bool practice_script_grave(unsigned keys) {
    if(!state.active)return false;
    if(!state.scripted_grave) {
        if(keys!=8)return false; /* SzDuel_Act state 0x18 opens the list. */
        grave_open(true);
    } else if(state.inspect) {
        inspect_act(keys);
    } else {
        grave_act(keys);
        if(!state.grave)state.scripted_grave=false;
    }
    return true;
}
void practice_act(unsigned pressed) {
    if(!state.active)return;
    ++state.frame;
    animation_phase+=animation_elapsed*30;
    tutorial_animate(animation_phase/1000000);animation_phase%=1000000;
    bool camera_transition=tutorial_state()->entry_pending||tutorial_state()->entry_tick||tutorial_state()->turn_camera;
    if(camera_transition)pressed=0; /* Do not open UI on an unfinished camera move. */
    bool live=live_duel();
    if(!live&&(pressed&DOTR_START)) {SzGame_Pop();return;}
    if(live&&SzDuel_GetTurnOwner()!=0&&tutorial_state()->result==DUEL_UNDECIDED)pressed=0;
    if(live&&(tutorial_state()->hidden_card!=CARD_NONE||tutorial_state()->result!=DUEL_UNDECIDED))
        pressed&=DOTR_CONFIRM|DOTR_CANCEL|DOTR_START;
    if(state.inspect&&!state.scripted_grave) {inspect_act(pressed);return;}
    if((pressed&DOTR_GRAVE)&&!state.scripted_grave) {
        if(state.grave) {state.grave=false;state.inspect=false;SzSound_PlaySE(0,5);return;}
        if(tutorial_state()->control==TUTORIAL_BOARD)grave_open(false);
        else SzSound_PlaySE(0,6);
        return;
    }
    if(state.grave&&!state.scripted_grave) {grave_act(pressed);return;}
    if(!live&&(pressed&DOTR_INSPECT)&&!state.scripted_grave&&tutorial_state()->control!=TUTORIAL_OPTIONS) {
        duel_ui_state_t ui=duel_ui_state();
        if(ui.card!=CARD_NONE||ui.hidden)inspect_open();
        return;
    }
    /* The recovered lesson consumes face-button presses for dialogue and
     * owns demonstration actions. Never mix live board moves into its script. */
    /* Card/camera/effect update counts use the same native30Hz clock as
     * skeletal motion. Queue edges across the intervening display frame.
     * Do not skip an unpresented state to catch up after a slow frame. */
    pending_keys|=pressed;
    logic_phase+=animation_elapsed*30;
    if(logic_phase>=1000000) {
        logic_phase%=1000000;
        tutorial_tick(pending_keys);pending_keys=0;
    }
    if(tutorial_state()->exit_requested) {SzGame_Pop();return;}
    DuelPlayer *p=DUEL_PLAYER(SzDuel_GetTurnOwner());state.cursor_x=p->cursorX;state.cursor_z=p->cursorZ;
    for(unsigned side=0;side<2;++side)state.life[side]=SzDuel_GetLP(side);
}
bool practice_resume_campaign(void) {
    if(!state.returning)return false;
    state.returning=false;
    if(state.origin==CAMPAIGN_MATCH) {
        campaign_map_duel_return(tutorial_state()->result==DUEL_PLAYER_WON);
        platform_music(4,1);
        platform_event("CAMPAIGN_DUEL_RETURN",state.arena);
    } else if(state.origin==PRACTICE_HELP) {
        platform_music(4,1);
        platform_event("PRACTICE_HELP_RETURN",state.lesson);
    } else {
        dialogue_practice_return();
        platform_event("PRACTICE_RETURN",10060);
    }
    return true;
}
