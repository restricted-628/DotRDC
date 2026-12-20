#include "practice.h"
#include "profile.h"
#include "dialogue.h"
#include "opening.h"
#include "campaign_map.h"
#include "tutorial.h"
#include "maple_controls.h"
#include "duel_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do {if(!(x)) {printf("PRACTICE FAIL line=%d step=%x frontier=%x control=%d %s\n",__LINE__,tutorial_step(),tutorial_state()->blocked,tutorial_state()->control,#x);free(before);return 1;}} while(0)
static void tap(unsigned buttons) {dotr_frame(buttons);dotr_frame(0);}
int practice_selftest(void) {
    u8 *before=malloc(sizeof(dotr_profiles));if(!before)return 1;
    maple_controls_t input={0};maple_input_t physical={.connected=true,.buttons=MAPLE_X|MAPLE_Y};
    CHECK(maple_controls_sample(&input,physical,MAPLE_MENU,0)==(DOTR_PAGE_PREV|DOTR_PAGE_NEXT));
    CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==(DOTR_SUMMON|DOTR_INSPECT));
    physical.buttons=0;physical.left=145;physical.right=145;
    CHECK(maple_controls_sample(&input,physical,MAPLE_SELECTED,0)==(DOTR_DEFENSE|DOTR_FACE_UP));
    CHECK(maple_controls_sample(&input,physical,MAPLE_SELECTED,12)==(DOTR_DEFENSE|DOTR_FACE_UP));
    physical.left=110;physical.right=110;
    CHECK(maple_controls_sample(&input,physical,MAPLE_SELECTED,12)==(DOTR_DEFENSE|DOTR_FACE_UP));
    /* Cancelling selection while R is held must NOT open the graveyard. */
    CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,12)==0);
    physical.left=96;physical.right=96;
    CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,12)==0);
    physical.right=145;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==0);
    physical.right=0;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==DOTR_GRAVE);
    CHECK(maple_controls_sample(&input,physical,MAPLE_GRAVE,0)==0);
    physical.right=0;CHECK(maple_controls_sample(&input,physical,MAPLE_GRAVE,0)==0);
    physical.right=145;CHECK(maple_controls_sample(&input,physical,MAPLE_GRAVE,0)==DOTR_PAGE_NEXT);
    physical.left=0;physical.right=0;CHECK(maple_controls_sample(&input,physical,MAPLE_SELECTED,12)==0);
    physical.left=145;physical.right=145;
    CHECK(maple_controls_sample(&input,physical,MAPLE_SELECTED,12)==(DOTR_ATTACK|DOTR_FACE_DOWN));
    CHECK(maple_controls_sample(&input,physical,MAPLE_DETAILS,0)==0);
    physical.connected=false;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==0);
    CHECK(!input.left&&!input.right&&!input.left_action&&!input.right_action);
    physical=(maple_input_t){.connected=true,.joyx=48,.joyy=-48};
    CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==(DOTR_RIGHT|DOTR_UP));
    physical.joyx=47;physical.joyy=-47;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==0);
    physical.left=145;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==0);
    physical.left=0;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==DOTR_OPTIONS);
    physical.right=145;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==0);
    physical.left=145;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==0);
    physical.buttons=MAPLE_START;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==DOTR_SURRENDER);
    physical.left=physical.right=0;CHECK(maple_controls_sample(&input,physical,MAPLE_DUEL_OTHER,0)==0);
    physical.buttons=0;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==0);
    physical.buttons=MAPLE_START;CHECK(maple_controls_sample(&input,physical,MAPLE_BOARD,0)==DOTR_START);
    dotr_boot();
    for(unsigned i=0;i<300;++i)dotr_frame(0);
    SzGame_SetMode(DOTR_CAMPAIGN,0);
    SzGame_SetMenuNum(1,12);SzGame_SetMenuNum(2,1);SzGame_SetMenuNum(3,1012);SzGame_SetMenuNum(4,1100);
    memcpy(before,dotr_profiles,sizeof(dotr_profiles));
    for(unsigned cycle=0;cycle<3;++cycle) {
        practice_request();CHECK(practice_init());
        const practice_state_t *s=practice_state();CHECK(s->active&&!s->requested);
        CHECK(s->leader[0]==60&&s->leader[1]==0&&s->life[0]==4000&&s->life[1]==4000);
        for(unsigned side=0;side<2;++side)for(unsigned i=0;i<40;++i)CHECK(s->deck[side][i]==(gSzData_ConstDeck[side+17][i+1]&4095));
        for(unsigned i=0;i<49;++i)CHECK(s->terrain[i]==7);
        CHECK(SzGame_GetMenuNum(1)==0&&SzGame_GetMenuNum(3)==32&&SzGame_GetMenuNum(4)==32);
        for(unsigned f=0;f<=TUTORIAL_TURN_CAMERA_UPDATES;++f) {
            tutorial_frame_submitted(tutorial_frame_token());practice_act(0);
        }
        CHECK(!tutorial_state()->entry_pending&&!tutorial_state()->turn_camera);
        /* Browsing pauses the demonstration, handles empty and both sides,
         * pages at five rows, and cannot mutate either graveyard. */
        if(cycle==2) {
            unsigned tick=tutorial_state()->frame;
            practice_elapsed(16667);
            for(unsigned f=0;f<60;++f)practice_act(0);
            CHECK(tutorial_state()->frame-tick==30);
            tick=tutorial_state()->frame;practice_elapsed(33334);
            for(unsigned f=0;f<30;++f)practice_act(0);
            CHECK(tutorial_state()->frame-tick==30);
        }
        unsigned frozen_step=tutorial_step();
        practice_act(DOTR_GRAVE);CHECK(s->grave&&!s->inspect);
        practice_act(DOTR_INSPECT);CHECK(!s->inspect);
        practice_act(DOTR_CANCEL);CHECK(!s->grave&&s->active);
        if(cycle==1) {
            for(unsigned i=0;i<7;++i)CHECK(SzDuel_AddGrave(0,156)>=0);
            CHECK(SzDuel_AddGrave(1,21)>=0);
            practice_act(DOTR_GRAVE);CHECK(s->grave&&s->grave_side==0);
            for(unsigned i=0;i<6;++i)practice_act(DOTR_DOWN);
            CHECK(s->grave_start[0]==2&&s->grave_cursor[0]==4);
            practice_act(DOTR_ATTACK);CHECK(s->grave_start[0]==0);
            practice_act(DOTR_DEFENSE);CHECK(s->grave_start[0]==2);
            practice_act(DOTR_RIGHT);CHECK(s->grave_side==1&&s->grave_cursor[1]==0);
            CHECK(practice_grave_card(1,0)==21&&practice_grave_card(1,1)==CARD_NONE);
            practice_act(DOTR_INSPECT);CHECK(s->inspect&&s->grave&&s->inspect_page==0);
            CHECK(duel_ui_state().card==21&&duel_ui_state().card_side==1);
            practice_act(DOTR_UP);CHECK(s->inspect_page==3);
            practice_act(DOTR_DOWN);CHECK(s->inspect_page==0);
            for(unsigned page=1;page<=4;++page) {practice_act(DOTR_DOWN);CHECK(s->inspect_page==page%4);}
            practice_act(DOTR_RIGHT|DOTR_DEFENSE);CHECK(s->grave_side==1&&s->grave_start[1]==0);
            CHECK(duel_ui_state().card==21);
            practice_act(DOTR_CANCEL);CHECK(!s->inspect&&s->grave);
            practice_act(DOTR_GRAVE);CHECK(!s->grave&&!s->inspect);
            CHECK(SzDuel_GetGraveCount(0)==7&&SzDuel_GetGraveCount(1)==1);
        }
        CHECK(tutorial_step()==frozen_step);
        unsigned step=tutorial_step();practice_act(DOTR_INSPECT);CHECK(s->inspect);
        for(unsigned i=0;i<20;++i)practice_act(DOTR_CONFIRM);
        CHECK(tutorial_step()==step);practice_act(DOTR_CANCEL);CHECK(!s->inspect&&s->active);
        for(unsigned i=0;i<20;++i)practice_act(DOTR_UP|DOTR_RIGHT|DOTR_PAGE_NEXT);
        CHECK(s->cursor_x==3&&s->cursor_z==6&&s->zoom==0); /* script owns the cursor */
        for(unsigned i=0;i<20;++i)practice_act(DOTR_DOWN|DOTR_LEFT|DOTR_PAGE_PREV);
        CHECK(s->cursor_x==3&&s->cursor_z==6&&s->zoom==0);
        if(cycle==0) {
            for(unsigned f=0;f<30000&&!tutorial_state()->blocked;++f) {
                if(tutorial_state()->control==TUTORIAL_HAND&&!s->inspect) {
                    unsigned slot=tutorial_state()->hand_slot,step=tutorial_step(),count=SzDuel_GetHandCount(SzDuel_GetTurnOwner());
                    if(count>1) {
                        practice_act(DOTR_INSPECT);CHECK(s->inspect&&s->inspect_from_hand);
                        practice_act(DOTR_RIGHT);CHECK(s->inspect_hand_slot==(slot+1)%count);
                        CHECK(duel_ui_state().card==(unsigned)(SzDuel_InqHand(SzDuel_GetTurnOwner(),s->inspect_hand_slot)&4095));
                        CHECK(!duel_ui_state().in_hand&&tutorial_state()->hand_slot==slot&&tutorial_step()==step);
                        practice_act(DOTR_LEFT);CHECK(s->inspect_hand_slot==slot);
                        practice_act(DOTR_CANCEL);CHECK(!s->inspect&&tutorial_state()->hand_slot==slot);
                    }
                }
                tutorial_frame_submitted(tutorial_frame_token());practice_act(f%12==0?DOTR_CONFIRM:0);
            }
            CHECK(tutorial_state()->battles==8&&tutorial_step()==0x9e&&tutorial_state()->complete);
            CHECK(memcmp(before,dotr_profiles,sizeof(dotr_profiles))!=0);
        }
        practice_shutdown();CHECK(memcmp(before,dotr_profiles,sizeof(dotr_profiles))==0);
        CHECK(SzGame_GetMenuNum(1)==12&&SzGame_GetMenuNum(2)==1&&SzGame_GetMenuNum(3)==1012&&SzGame_GetMenuNum(4)==1100);
        CHECK(practice_resume_campaign()&&!practice_resume_campaign());
        CHECK(dialogue_state()->scene==10060);
    }
    /* Actual intro -> yes -> mode one -> Start -> same dialogue/name state. */
    practice_reset();opening_init();
    for(unsigned i=0;i<300;++i)dotr_frame(0);
    for(unsigned f=0;f<15000 && dialogue_state()->phase!=DIALOGUE_PRACTICE;++f) {
        const dialogue_state_t *w=dialogue_state();
        if(!opening_state()->complete) {
            if(opening_state()->talkStep==4)tap(DOTR_CONFIRM);else dotr_frame(0);
        } else if(w->phase==DIALOGUE_TALK&&w->talkStep==4)tap(DOTR_CONFIRM);
        else if(w->phase==DIALOGUE_NAME) {
            if(w->length)tap(DOTR_START);else {tap(DOTR_CONFIRM);for(unsigned j=0;j<5;++j)dotr_frame(0);}
        } else dotr_frame(0);
    }
    CHECK(opening_state()->complete&&dialogue_state()->phase==DIALOGUE_PRACTICE);
    u16 name[12];memcpy(name,dialogue_state()->name,sizeof(name));
    memcpy(before,dotr_profiles,sizeof(dotr_profiles));
    for(unsigned i=0;i<17;++i)dotr_frame(0);
    tap(DOTR_START);
    for(unsigned i=0;i<300;++i)dotr_frame(0);
    CHECK(dotr_status().mode==DOTR_DUEL&&practice_state()->active);
#ifndef __DREAMCAST__
    /* Drive the real resident path through both same-mode replacements. */
    unsigned depth = modeIndex;
    for (unsigned frame = 0; frame < 30000 && practice_state()->lesson < 2; ++frame) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(frame % 12 == 0 ? DOTR_CONFIRM : 0);
        CHECK(modeIndex == depth && !tutorial_state()->blocked);
    }
    CHECK(practice_state()->active && practice_state()->lesson == 2);
    CHECK(SzGame_GetMenuNum(3) == 34 && SzGame_GetMenuNum(4) == 34);
    CHECK(memcmp(before,dotr_profiles,sizeof(dotr_profiles)) != 0);
    for (unsigned frame = 0; frame < 180; ++frame) dotr_frame(0);
    puts("DOTR PRACTICE CHAIN PASS lesson_1_to_2_to_3=1 stack_depth_preserved=1");
    for (unsigned frame = 0; frame < 30000 && tutorial_state()->battles < 1; ++frame) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(frame % 12 == 0 ? DOTR_CONFIRM : 0);
        CHECK(practice_state()->lesson == 2 && !tutorial_state()->blocked);
    }
    const tutorial_state_t *lesson_three = tutorial_state();
    CHECK(lesson_three->battles == 1 && lesson_three->overruns == 7);
    CHECK(tutorial_step() == 0xb5 && SzDuel_GetGraveCount(0) >= 3);
    CHECK(!lesson_three->battle_capture_pending&&lesson_three->units[0][1].z==5);
    for (unsigned frame = 0; frame < 30000 && !lesson_three->crush_destroyed; ++frame) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(frame % 12 == 0 ? DOTR_CONFIRM : 0);
        CHECK(practice_state()->lesson == 2 && !lesson_three->blocked);
    }
    CHECK(lesson_three->crush_destroyed == 1 && !lesson_three->units[0][2].active);
    CHECK(practice_grave_card(0,SzDuel_GetGraveCount(0)-1) == 151);
    CHECK(tutorial_step() == 0xc9 && lesson_three->crush_phase == 3);
    for (unsigned frame = 0; frame < 50 && lesson_three->control == TUTORIAL_CRUSH; ++frame) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(0);
    }
    CHECK(lesson_three->control == TUTORIAL_BOARD);
    puts("DOTR LESSON THREE PASS magic_collision_directions=1 favored_move=2 labyrinth=1 terrain_battle=1 crush_grave_and_return=1");
    tap(DOTR_CANCEL);CHECK(dotr_status().mode==DOTR_DUEL&&practice_state()->active);
    bool forced_reveal=false,destiny_effect=false;
    for (unsigned frame = 0; frame < 30000 && !lesson_three->complete; ++frame) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(frame % 12 == 0 ? DOTR_CONFIRM : 0);
        CHECK(practice_state()->lesson == 2 && !lesson_three->blocked);
        if(lesson_three->control==TUTORIAL_REVEAL) {
            const tutorial_unit_t *u=&lesson_three->units[0][1];
            CHECK(u->active && u->card==156 && u->x==3 && u->z==1);
            CHECK(!!(u->flags&16)==(lesson_three->reveal_ticks>=LEADER_REVEAL_FLIP));
            if(lesson_three->reveal_ticks>=LEADER_REVEAL_FLIP)forced_reveal=true;
        }
        if(lesson_three->control==TUTORIAL_DESTINY&&lesson_three->destiny_tick==DESTINY_CHILD_START+20) {
            CHECK(SzDuel_InqDestinyFlag(0)==2&&SzDuel_GetHandCount(0)<5);
            CHECK(lesson_three->message_open&&lesson_three->message==0x115);
            destiny_effect=true;
        }
    }
    CHECK(lesson_three->complete && tutorial_step() == 0x120);
    CHECK(forced_reveal && destiny_effect && SzDuel_InqDestinyFlag(0)==0x82);
    puts("DOTR PRACTICE COMPLETION PASS all_three_campaign_lessons=1 destiny_draw=1 leader_reveal=1");
#else
    /* Startup tests run before the renderer is enabled. Drive the same
     * submitted-frame gate as the live entrance before attempting to exit. */
    for(unsigned frame=0;frame<=TUTORIAL_TURN_CAMERA_UPDATES;++frame) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(0);
    }
    CHECK(!tutorial_state()->entry_pending&&!tutorial_state()->turn_camera);
    tap(DOTR_START);
#endif
#ifndef __DREAMCAST__
    extern unsigned test_stonehenge_starts(void);
    unsigned stonehenge_starts=test_stonehenge_starts();
    for(unsigned i=0;i<300;++i) {
        dotr_frame(0);
        if(dotr_loading_active()||SzFade_IsDoing(1))
            CHECK(test_stonehenge_starts()==stonehenge_starts);
    }
    CHECK(test_stonehenge_starts()==stonehenge_starts+1);
#else
    for(unsigned i=0;i<300;++i)dotr_frame(0);
#endif
    CHECK(dotr_status().mode==DOTR_CAMPAIGN&&!practice_state()->active);
    CHECK(memcmp(before,dotr_profiles,sizeof(dotr_profiles))==0);
    CHECK(dialogue_state()->scene==10060&&dialogue_state()->phase==DIALOGUE_TALK);
    CHECK(opening_state()->complete&&memcmp(name,dialogue_state()->name,sizeof(name))==0);
#ifndef __DREAMCAST__
    /* Finish the intro and enter the post-intro Help route normally. */
    for(unsigned i=0;i<16000&&!campaign_map_state()->active;++i) {
        const dialogue_state_t *w=dialogue_state();
        if(w->phase==DIALOGUE_TALK&&w->talkStep==4)tap(DOTR_CONFIRM);
        else if(w->phase==DIALOGUE_DECK)tap(DOTR_START);
        else if(w->phase==DIALOGUE_FACTION)tap(w->choice?DOTR_START:DOTR_DOWN);
        else dotr_frame(0);
    }
    CHECK(dotr_status().mode==DOTR_CAMPAIGN&&campaign_map_state()->active&&!campaign_map_state()->faction);
    for(unsigned i=0;i<6000&&!campaign_map_state()->window_presented;++i) {
        const dialogue_state_t *w=dialogue_state();
        bool confirm=campaign_map_state()->flow.phase==CAMPAIGN_FLOW_BREST_WAIT||
            (w->phase==DIALOGUE_TALK&&w->talkStep==4);
        dotr_frame(confirm?DOTR_CONFIRM:0);
    }
    CHECK(campaign_map_state()->window_presented);
    tap(DOTR_PAGE_NEXT);
    float map_x=campaign_map_state()->x,map_z=campaign_map_state()->z;
    unsigned map_focus=campaign_map_state()->focus,map_zoom=campaign_map_state()->zoom;
    memcpy(before,dotr_profiles,sizeof(dotr_profiles));
    tap(DOTR_START);
    for(unsigned i=0;i<8;++i)dotr_frame(0);
    tap(DOTR_RIGHT);tap(DOTR_DOWN);tap(DOTR_CONFIRM);
    for(unsigned i=0;i<8;++i)dotr_frame(0);
    CHECK(campaign_map_state()->panel==MAP_HELP&&campaign_map_state()->panel_step==8&&campaign_map_state()->panel_pick==0);
    tap(DOTR_CANCEL);
    for(unsigned i=0;i<8;++i)dotr_frame(0);
    CHECK(campaign_map_state()->panel==MAP_NO_ICON&&dotr_status().mode==DOTR_CAMPAIGN);
    tap(DOTR_CONFIRM);
    for(unsigned i=0;i<8;++i)dotr_frame(0);
    tap(DOTR_UP);
    CHECK(campaign_map_state()->panel_pick==4);
    tap(DOTR_CONFIRM);
    bool grave0=false,grave1=false,detail=false,options=false,rotate=false,tilt=false,zoom=false;
    const tutorial_state_t *lesson_five=tutorial_state();
    for(unsigned frame=0;frame<16000;++frame) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(frame%12==0?DOTR_CONFIRM:0);
        if(!practice_state()->active)continue;
        CHECK(practice_state()->origin==PRACTICE_HELP&&practice_state()->lesson==4&&!lesson_five->blocked);
        if(practice_state()->grave) {
            grave0|=practice_state()->grave_side==0;grave1|=practice_state()->grave_side==1;
            detail|=practice_state()->inspect;
        }
        options|=lesson_five->control==TUTORIAL_OPTIONS;
        const DuelPlayer *p=DUEL_PLAYER(0);
        rotate|=p->cameraOrbit[1]!=0x4000;tilt|=p->cameraOrbit[2]!=0x2000;zoom|=p->cameraOrbit[0]!=200;
        if(lesson_five->complete)break;
    }
    CHECK(lesson_five->complete&&tutorial_step()==0x45&&grave0&&grave1&&detail&&options&&rotate&&tilt&&zoom);
    CHECK(DUEL_PLAYER(0)->cameraOrbit[0]==200&&DUEL_PLAYER(0)->cameraOrbit[1]==0x4000&&DUEL_PLAYER(0)->cameraOrbit[2]==0x2000);
    for(unsigned i=0;i<300;++i)dotr_frame(0);
    CHECK(dotr_status().mode==DOTR_CAMPAIGN&&!practice_state()->active);
    CHECK(campaign_map_state()->active&&campaign_map_state()->focus==map_focus&&campaign_map_state()->zoom==map_zoom);
    CHECK(campaign_map_state()->x==map_x&&campaign_map_state()->z==map_z);
    CHECK(!practice_state()->returning&&memcmp(before,dotr_profiles,sizeof(dotr_profiles))==0);
    puts("DOTR LESSON FIVE PASS graveyard_both_sides=1 card_details=1 options=1 scripted_orbit_tilt_zoom_and_reset=1");
    CHECK(campaign_map_state()->hud_open&&campaign_map_state()->hover_icon==MAP_HELP);
    tap(DOTR_CONFIRM);
    for(unsigned i=0;i<8;++i)dotr_frame(0);
    tap(DOTR_UP);tap(DOTR_UP);
    CHECK(campaign_map_state()->panel_pick==3);
    extern unsigned test_card_sound_count(unsigned);
    unsigned fusion_move=test_card_sound_count(76),fusion_charge=test_card_sound_count(58);
    unsigned fusion_impact=test_card_sound_count(59);
    tap(DOTR_CONFIRM);
    bool fusing=false,first_fusion=false;
    const tutorial_state_t *lesson_four=tutorial_state();
    for(unsigned i=0;i<9000&&!first_fusion;++i) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(i%12==0?DOTR_CONFIRM:0);
        if(!practice_state()->active)continue;
        CHECK(practice_state()->lesson==3&&!lesson_four->blocked);
        fusing|=lesson_four->control==TUTORIAL_COMBINE;
        const tutorial_unit_t *result=&lesson_four->units[0][1];
        first_fusion=fusing&&result->active&&result->card==9;
    }
    CHECK(first_fusion&&SzDuel_GetSummonPower(0)==1);
    CHECK(test_card_sound_count(76)==fusion_move+1);
    CHECK(test_card_sound_count(58)==fusion_charge+1);
    CHECK(test_card_sound_count(59)==fusion_impact+1);
    CHECK(SzDuel_GetGraveCount(0)==2&&SzDuel_GetHandCount(0)==3);
    CHECK(practice_grave_card(0,0)==7&&practice_grave_card(0,1)==294);
    for(unsigned i=0;i<12000&&tutorial_step()<0x5d;++i) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(i%12==0?DOTR_CONFIRM:0);
        CHECK(!lesson_four->blocked);
    }
    CHECK(tutorial_step()==0x5d);
    CHECK(lesson_four->units[0][1].active&&lesson_four->units[0][1].card==9);
    CHECK(SzDuel_GetSummonPower(0)==2);
    unsigned circle=0,mirror=0,ritual=0,mirror_flash=0,mirror_scatter=0,ritual_materials=0,ritual_result=0;
    unsigned mirror_grave=0,ritual_grave=0;
    for(unsigned i=0;i<40000&&!lesson_four->complete;++i) {
        tutorial_frame_submitted(tutorial_frame_token());
        dotr_frame(i%12==0?DOTR_CONFIRM:0);
        CHECK(!lesson_four->blocked);
        if(lesson_four->control!=TUTORIAL_REACTION)continue;
        const tutorial_reaction_t *r=&lesson_four->reaction;
        unsigned side=r->caster_side,opponent=side^1;
        if(r->kind==TUTORIAL_CIRCLE) {
            const tutorial_unit_t *u=&lesson_four->units[opponent][r->subject];
            if(r->circle_phase==CIRCLE_ACTIVATE) {
                CHECK(lesson_four->units[side][r->caster].active&&!u->curse);
            }
            if(r->circle_phase==CIRCLE_STRIKE) {
                CHECK(!lesson_four->units[side][r->caster].active&&!u->curse);
            }
            if(r->circle_phase!=CIRCLE_RETURN||r->tick)continue;
            CHECK(u->active&&u->curse==3&&u->stat_modifier==-600);
            ++circle;
            continue;
        }
        if(r->kind==TUTORIAL_MIRROR_FORCE) {
            CHECK(r->targets==0x0e&&lesson_four->units[opponent][0].active);
            if(r->phase==REACTION_FLASH&&!r->tick) {
                CHECK(!lesson_four->units[side][r->caster].active);
                mirror_grave=SzDuel_GetGraveCount(opponent);
                ++mirror_flash;
            }
            if(r->phase==REACTION_SCATTER&&!r->tick) {
                CHECK(r->scatter_slot>=1&&r->scatter_slot<=3);
                CHECK(SzDuel_GetGraveCount(opponent)==mirror_grave);
                for(unsigned j=1;j<4;++j) {
                    CHECK(lesson_four->units[opponent][j].active);
                    CHECK(!tutorial_field_card_alpha(lesson_four,opponent,j));
                    CHECK((tutorial_reaction_model_scale(lesson_four,opponent,j)==0)==(j!=r->scatter_slot));
                }
                ++mirror_scatter;
            }
            if(r->phase!=REACTION_RETURN||r->tick)continue;
            CHECK(!lesson_four->units[side][r->caster].active);
            for(unsigned j=1;j<4;++j)CHECK(!lesson_four->units[opponent][j].active);
            CHECK(SzDuel_GetGraveCount(opponent)==mirror_grave+3);
            ++mirror;
        } else {
            if(r->phase==REACTION_ACTIVATION&&!r->tick) {
                CHECK(lesson_four->units[side][r->caster].active);
                ritual_grave=SzDuel_GetGraveCount(side);
            }
            if(r->phase==REACTION_RITUAL&&r->tick==RITUAL_MATERIALS_STATUS) {
                CHECK(!r->result_slot&&!lesson_four->units[side][r->caster].active);
                CHECK(SzDuel_GetGraveCount(side)==ritual_grave+4);
                for(unsigned j=1;j<4;++j)CHECK(!lesson_four->units[side][j].active);
                ++ritual_materials;
            }
            if(r->phase==REACTION_RITUAL&&r->tick==RITUAL_RESULT_TICK) {
                CHECK(r->result_slot==1&&lesson_four->units[side][1].active);
                reaction_unit_pose_t card=tutorial_reaction_pose(lesson_four,side,1);
                CHECK(card.x==0&&card.y==130.0f&&card.z==0);
                CHECK(!tutorial_reaction_model_scale(lesson_four,side,1));
                CHECK(!tutorial_field_card_alpha(lesson_four,side,0));
                ++ritual_result;
            }
            if(r->phase!=REACTION_RETURN||r->tick)continue;
            const tutorial_unit_t *u=&lesson_four->units[side][1];
            CHECK(r->targets==0x0e&&u->active&&u->card==2&&u->x==3&&u->z==4);
            CHECK(!lesson_four->units[side][2].active&&!lesson_four->units[side][3].active);
            ++ritual;
        }
    }
    CHECK(lesson_four->complete&&tutorial_step()==0x142&&circle==2&&mirror==1&&ritual==1);
    CHECK(mirror_flash==1&&mirror_scatter==1&&ritual_materials==1&&ritual_result==1);
    for(unsigned i=0;i<300;++i)dotr_frame(0);
    CHECK(dotr_status().mode==DOTR_CAMPAIGN&&!practice_state()->active);
    CHECK(!practice_state()->returning&&memcmp(before,dotr_profiles,sizeof(dotr_profiles))==0);
    puts("DOTR LESSON FOUR PASS fusion=1 incompatible_pair=1 three_card_chain=1 circle_reactions=2 mirror_force_targets=3 mirror_removal_after_scatter=1 ritual_offerings_then_result=1");
    puts("DOTR MAP HELP PASS wraps=1 cancel_stays_on_map=1 selected_lessons_4_and_5=1 restores_profiles_and_map_camera=1");
#endif
    free(before);practice_reset();puts("DOTR PRACTICE SELFTEST PASS fixed_decks=2 profile_restore=3 mode_roundtrip=1 maple_actions=1 context_triggers=1 held_trigger_guard=1 cancel_stays=1 graveyard_empty_both_sides_scroll_inspect=1");return 0;
}
