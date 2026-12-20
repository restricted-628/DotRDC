#include "campaign_map.h"
#include "campaign_deck.h"
#include "dialogue.h"
#include "dotr_pad.h"
#include "duel_core.h"
#include "duel_ui.h"
#include "profile.h"
#include "practice.h"
#include "tutorial.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do {if(!(x)) {printf("DOTR MAP TEST FAIL line=%d: %s\n",__LINE__,#x);return 1;}} while(0)
static void submitted_frame(unsigned pressed,unsigned held) {
    campaign_map_act(pressed,held);campaign_map_frame_submitted(campaign_map_frame_token());
}
static void story_frame(void) {
    dialogue_act(DOTR_CONFIRM,DOTR_CONFIRM);
    submitted_frame(0,0);
    campaign_map_launch_encounter();
}
static bool point_at(unsigned place) {
    const campaign_map_t *m=campaign_map_state();
    for(unsigned i=0;i<100;++i) {
        if(m->hover_place==(int)place&&m->window_presented)return true;
        float x,y,radius;
        if(!campaign_map_place_screen(place,&x,&y,&radius))return false;
        float dx=x-m->hand_x,dy=y-m->hand_y;
        unsigned keys=(dx>8?DOTR_RIGHT:dx<-8?DOTR_LEFT:0)|(dy>8?DOTR_DOWN:dy<-8?DOTR_UP:0);
        submitted_frame(0,keys);
    }
    return false;
}
static uint32_t profile_hash(void) {
    uint32_t hash=2166136261u;
    for(unsigned side=0;side<2;++side)for(unsigned i=0;i<sizeof(dotr_profiles[side]);++i)
        hash=(hash^dotr_profiles[side][i])*16777619u;
    return hash;
}
static int deck_test(void) {
    u8 *backup=malloc(sizeof(dotr_profiles[0]));
    CHECK(backup);
    memcpy(backup,SzData_GetData(0),sizeof(dotr_profiles[0]));
    SzData_SetupFromConstDeck(0,0);
    /* Stock a second legal deck with different, owned copies and leave
     * the potential leader in the trunk. */
    for(int i=1;i<=CAMPAIGN_DECK_CARDS;++i) {
        int card=SzData_GetConstDeck(0,i);
        CHECK(SzData_AddBag(0,0,card)&&SzData_PushDeck(0,1,card));
    }
    CHECK(SzData_AddBag(0,0,34)&&SzData_PushDeckLeader(0,1,34));
    CHECK(SzData_AddBag(0,0,0));
    campaign_map_restore(0,2,0);
    for(unsigned i=0;i<30;++i)submitted_frame(0,0);
    submitted_frame(DOTR_START,0);
    for(unsigned i=0;i<8;++i)submitted_frame(0,0);
    submitted_frame(DOTR_CONFIRM,0);
    const campaign_map_t *m=campaign_map_state();
    const campaign_deck_t *d=campaign_deck_state();
    CHECK(m->panel==MAP_DECK&&d->slot==0&&campaign_deck_leader()==34);
    for(unsigned i=0;i<8;++i)submitted_frame(0,0);
    submitted_frame(DOTR_PAGE_NEXT,0);CHECK(d->slot==1&&d->trunk[0]==0);
    submitted_frame(DOTR_START,0);CHECK(SzData_GetLeader(0,1)==34);
    CHECK(SzData_SetRankDirect(0,0,1)==1);
    submitted_frame(DOTR_START,0);
    CHECK(SzData_GetLeader(0,1)==0&&SzData_GetBagCount(0,0,3)==0&&SzData_GetBagCount(0,34,3)==1);
    CHECK(campaign_deck_leader()==34);
    submitted_frame(DOTR_RIGHT,0);
    submitted_frame(DOTR_CONFIRM,0);CHECK(SzData_GetDeckCount(0,1)==39);
    submitted_frame(DOTR_START,0);CHECK(SzData_GetCurrentDeck(0)==0);
    int removed=SzData_GetConstDeck(0,1);
    submitted_frame(DOTR_LEFT,0);
    for(unsigned i=0;i<d->count[0]&&d->trunk[d->cursor[0]]!=removed;++i)submitted_frame(DOTR_DOWN,0);
    CHECK(d->trunk[d->cursor[0]]==removed);
    submitted_frame(DOTR_CONFIRM,0);CHECK(SzData_GetDeckCount(0,1)==40);
    submitted_frame(DOTR_RIGHT,0);
    submitted_frame(DOTR_START,0);
    CHECK(campaign_deck_active(SzData_GetData(0))==1&&campaign_deck_leader()==0);
    CHECK(campaign_deck_ready(SzData_GetData(0),1)&&!campaign_deck_ready(SzData_GetData(0),2));
    removed=SzData_GetCardNo(0,1,d->deck_entries[d->cursor[1]]);
    submitted_frame(DOTR_CONFIRM,0);CHECK(SzData_GetDeckCount(0,1)==39);
    submitted_frame(DOTR_CANCEL,0);CHECK(!m->panel_closing);
    CHECK(SzData_PushDeck(0,1,removed));
    submitted_frame(DOTR_INSPECT,0);CHECK(d->view_card!=CARD_NONE);
    submitted_frame(DOTR_RIGHT,0);CHECK(d->view_angle==1024);
    submitted_frame(DOTR_CANCEL,0);CHECK(d->view_card==CARD_NONE&&!m->panel_closing);
    submitted_frame(DOTR_LEFT,0);
    int offered=d->trunk[d->cursor[0]];
    CHECK(SzData_AddBag(0,0,offered));
    unsigned old_copies=SzData_GetBagCount(0,offered,-1);
    unsigned old_count=SzData_GetBagCountAll(0),old_duels=campaign_deck_reincarnation_count();
    campaign_deck_set_reincarnation_count(4);
    submitted_frame(DOTR_OPTIONS,0);CHECK(!d->reincarnate_confirm);
    campaign_deck_record_duel();
    submitted_frame(DOTR_OPTIONS,0);CHECK(d->reincarnate_confirm);
    submitted_frame(DOTR_CANCEL,0);CHECK(!d->reincarnate_confirm&&SzData_GetBagCountAll(0)==(int)old_count);
    submitted_frame(DOTR_OPTIONS,0);submitted_frame(DOTR_CONFIRM,0);
    CHECK(d->reincarnate_result&&campaign_deck_reincarnation_count()==0);
    CHECK(SzData_GetBagCountAll(0)==(int)old_count+2&&SzData_GetBagCount(0,offered,-1)==(int)old_copies-1);
    submitted_frame(DOTR_CONFIRM,0);CHECK(!d->reincarnate_result);
    campaign_deck_set_reincarnation_count(old_duels);
    submitted_frame(DOTR_CANCEL,0);CHECK(m->panel_closing);
    memcpy(SzData_GetData(0),backup,sizeof(dotr_profiles[0]));
    free(backup);
    campaign_map_reset();
    puts("DOTR DECK TEST PASS: ranked leader, alternate decks, model viewer controls and five-duel reincarnation");
    return 0;
}
static void duel_frame(unsigned keys) {
    tutorial_frame_submitted(tutorial_frame_token());
    tutorial_animate(1);
    tutorial_tick(keys);
}
#ifndef __DREAMCAST__
static int campaign_face_down_test(void) {
    duel_setup_t setup;CHECK(duel_setup_practice(&setup,0));
    memset(setup.terrain,7,sizeof(setup.terrain));
    setup.first_side=0;setup.player[1]=2;
    for(unsigned i=0;i<40;++i)setup.deck[0][i]=26;
    CHECK(tutorial_start_campaign(&setup));
    const tutorial_state_t *t=tutorial_state();
    bool hidden=false,revealed=false;
    for(unsigned i=0;i<220;++i) {
        duel_frame(DOTR_CONFIRM);
        if(t->entry_tick==DUEL_ENTRY_SUMMON)hidden=tutorial_entry_leader_alpha(t)==0;
        if(t->entry_tick==DUEL_ENTRY_REVEAL+16)revealed=tutorial_entry_leader_alpha(t)==1;
        if(!t->entry_tick&&!t->turn_camera&&!t->entry_pending)break;
    }
    CHECK(hidden&&revealed&&!t->entry_tick&&!t->turn_camera&&t->control==TUTORIAL_BOARD);
    SzDuel_CalcSummonPower(0,DUEL_CALC_SET,12);
    CHECK(SzDuel_SetPlayerCur(0,3,6));
    duel_frame(DOTR_SUMMON);CHECK(t->control==TUTORIAL_SUMMON_SQUARE);
    duel_frame(DOTR_UP);
    for(unsigned i=0;i<12;++i)duel_frame(0);
    duel_frame(DOTR_CONFIRM);
    for(unsigned i=0;i<90;++i)duel_frame(0);
    CHECK(t->control==TUTORIAL_HAND);
    duel_frame(DOTR_CONFIRM);
    for(unsigned i=0;i<20;++i)duel_frame(0);
    CHECK(t->control==TUTORIAL_PLACE);
    duel_frame(DOTR_CONFIRM);
    for(unsigned i=0;i<25;++i)duel_frame(0);
    const tutorial_unit_t *u=&t->units[0][1];
    CHECK(t->control==TUTORIAL_BOARD&&u->card==26&&u->z==5&&!(u->flags&21));
    duel_frame(DOTR_CONFIRM);CHECK(t->control==TUTORIAL_MOVE);
    duel_frame(DOTR_CONFIRM);CHECK(t->control==TUTORIAL_BOARD&&!(u->flags&21));
    duel_frame(DOTR_CONFIRM);duel_frame(DOTR_LEFT);
    for(unsigned i=0;i<12;++i)duel_frame(0);
    duel_frame(DOTR_CONFIRM);
    for(unsigned i=0;i<30;++i)duel_frame(0);
    CHECK(t->control==TUTORIAL_BOARD&&u->x==2&&u->z==5&&(u->flags&1)&&!(u->flags&20));
    puts("DOTR DUEL ENTRY AND SET PASS: leader reveal gates input; face-down set keeps its move");
    return 0;
}
static int collection_rewards_test(void) {
    u8 *backup=malloc(sizeof(dotr_profiles));CHECK(backup);
    memcpy(backup,dotr_profiles,sizeof(dotr_profiles));
    unsigned count=campaign_deck_reincarnation_count(),side=profileZeroSide;
    int menu=SzGame_GetMenuNum(28);
    SzData_SetRoseFlag(0);SzData_SetupFromConstDeck(0,0);
    campaign_deck_set_reincarnation_count(0);SzGame_SetMenuNum(28,3);
    unsigned leader=0;
    while(leader<683&&!duel_card_leader_ability(leader,0,1))++leader;
    CHECK(leader<683&&SzData_SetRankDirect(0,leader,4));
    duel_setup_t setup;CHECK(duel_setup_practice(&setup,0));
    setup.stage=2;setup.player[0]=100;setup.player[1]=2;setup.leader[0]=leader;
    memset(setup.terrain,7,sizeof(setup.terrain));
    const tutorial_state_t *t=tutorial_state();
    unsigned hidden=SzData_SearchTreasure(2,6,3,1);
    CHECK(hidden==723);
    int copies=SzData_GetBagCount(0,hidden,-1);
    for(unsigned attempt=0;attempt<2;++attempt) {
        CHECK(tutorial_start_campaign(&setup));
        for(unsigned i=0;i<220;++i)duel_frame(0);
        CHECK(SzDuel_MoveUnit(0,0,5,3)&&SzDuel_SetPlayerCur(0,5,3));
        duel_frame(DOTR_CONFIRM);CHECK(t->control==TUTORIAL_MOVE);
        CHECK(SzDuel_SetPlayerCur(0,6,3));duel_frame(DOTR_CONFIRM);
        for(unsigned i=0;i<20&&t->control!=TUTORIAL_BOARD;++i)duel_frame(0);
        CHECK(SzData_GetTreasureFlag(0,2)&&SzData_GetBagCount(0,hidden,-1)==copies+1);
        CHECK(t->hidden_card==(attempt?CARD_NONE:hidden));
        if(!attempt) {duel_frame(DOTR_CONFIRM);CHECK(t->hidden_card==CARD_NONE);}
    }
    unsigned promotion=0;
    while(promotion<683&&(promotion==leader||SzData_GetRank(0,promotion)!=0))++promotion;
    CHECK(promotion<683);
    if(!SzData_GetBagCount(0,promotion,-1))CHECK(SzData_AddBag(0,0,promotion));
    CHECK(SzData_CalcExp(0,promotion,DUEL_CALC_SET,500));
    CHECK(SzDuel_GetCardConstInfo(60)->dpWithFlags&0x2000);
    for(unsigned i=0;i<8;++i)CHECK(SzDuel_AddGrave(1,60)>=0);
    int before=SzData_GetBagCount(0,60,-1);
    SzDuel_CalcLP(1,DUEL_CALC_SET,0);
    for(unsigned i=0;i<30;++i)duel_frame(0);
    CHECK(SzData_GetRank(0,promotion)==1&&t->rank_count==1&&t->rank_changes[0]==promotion);
    CHECK(t->result==DUEL_PLAYER_WON&&campaign_deck_reincarnation_count()==1);
    duel_frame(DOTR_CONFIRM);CHECK(t->result_acknowledged&&!t->rank_cursor);
    duel_frame(DOTR_CONFIRM);CHECK(t->rank_cursor==1&&t->reward_count>=8);
    for(unsigned i=0;i<3;++i) {unsigned card=tutorial_reel_card(i,0);duel_frame(DOTR_CONFIRM);CHECK(tutorial_reel_card(i,0)==card);}
    CHECK(t->reward_stopped==3&&SzData_GetBagCount(0,60,-1)==before+1);
    duel_frame(DOTR_CONFIRM);CHECK(t->complete&&campaign_deck_reincarnation_count()==1);
    memcpy(dotr_profiles,backup,sizeof(dotr_profiles));free(backup);
    SzData_SetRoseFlag(side);SzGame_SetMenuNum(28,menu);campaign_deck_set_reincarnation_count(count);
    puts("DOTR COLLECTION PASS hidden card one-time pickup, rank progression, reel stops and unique awards");
    return 0;
}
#endif
static bool finish_cpu_turn(void) {
    const tutorial_state_t *t=tutorial_state();
    for(unsigned i=0;i<1800&&(SzDuel_GetTurnOwner()==1||t->turn_camera);++i) {
        if(t->blocked)return false;
        duel_frame(0);
    }
    return !t->blocked&&SzDuel_GetTurnOwner()==0&&t->result==DUEL_UNDECIDED;
}
static bool strategy_fixture(unsigned controller,bool draw) {
    duel_setup_t setup;
    if(!duel_setup_practice(&setup,0))return false;
    memset(setup.terrain,7,sizeof(setup.terrain));
    setup.first_side=1;setup.player[1]=controller;setup.shuffle[1]=false;
    for(unsigned i=0;i<40;++i)setup.deck[1][i]=26;
    if(controller==2)setup.deck[1][0]=798; /* Cocoon keeps Weevil in guard mode. */
    if(!tutorial_start_campaign(&setup))return false;
    SzDuel_SetHandPhase(1,draw);
    return true;
}
static bool cpu_combo_snapshot(unsigned first,unsigned second,unsigned result,bool equip) {
    const tutorial_state_t *t=tutorial_state();
    bool hidden=false;
    for(unsigned i=0;i<600&&t->control!=TUTORIAL_COMBINE;++i) {
        duel_frame(0);
        if(t->control!=TUTORIAL_HAND)continue;
        duel_ui_state_t ui=duel_ui_state();
        if(!ui.in_hand||!ui.hidden||ui.card!=CARD_NONE||ui.players[1].hand!=5)return false;
        hidden=true;
    }
    const tutorial_combo_t *combo=&t->combo;
    return hidden&&t->control==TUTORIAL_COMBINE&&combo->side==1&&combo->count==2&&
        ((combo->cards[0]==first&&combo->cards[1]==second)||(combo->cards[0]==second&&combo->cards[1]==first))&&
        combo->results[0]==result&&(equip?combo->equip_mask==1:combo->fusion_mask==1);
}
static int campaign_strategy_test(void) {
    const tutorial_state_t *t=tutorial_state();
    CHECK(strategy_fixture(2,false));
    SzDuel_AddUnit(1,3,2,26,0);
    CHECK(finish_cpu_turn()&&(t->units[1][1].flags&8));
    CHECK(strategy_fixture(2,false));
    SzDuel_AddUnit(1,3,2,26,0);SzDuel_AddUnit(1,1,0,402,0);
    CHECK(finish_cpu_turn()&&!(t->units[1][1].flags&8)&&t->units[1][1].z==3);
    CHECK(strategy_fixture(2,true));
    SzDuel_CalcSummonPower(1,DUEL_CALC_SET,12);
    CHECK(SzDuel_AddHand(1,401)>=0&&SzDuel_AddHand(1,798)>=0);
    CHECK(cpu_combo_snapshot(401,798,427,false));
    CHECK(finish_cpu_turn()&&t->units[1][1].card==427&&t->units[1][1].equip_bonus==0);
    CHECK(strategy_fixture(2,true));
    SzDuel_CalcSummonPower(1,DUEL_CALC_SET,12);
    CHECK(SzDuel_AddHand(1,156)>=0&&SzDuel_AddHand(1,752)>=0);
    CHECK(cpu_combo_snapshot(156,752,156,true));
    CHECK(finish_cpu_turn()&&t->units[1][1].card==156&&t->units[1][1].equip_bonus==500);

    CHECK(strategy_fixture(3,false));
    SzDuel_AddUnit(1,3,1,26,0);
    CHECK(finish_cpu_turn()&&t->units[1][1].x==2&&t->units[1][1].z==1);

    CHECK(strategy_fixture(4,false));
    SzDuel_AddUnit(1,3,2,518,0);
    CHECK(finish_cpu_turn()&&t->units[1][1].x==4&&t->units[1][1].z==2);
    CHECK(strategy_fixture(4,true));
    SzDuel_CalcSummonPower(1,DUEL_CALC_SET,12);
    CHECK(SzDuel_AddHand(1,342)>=0&&SzDuel_AddHand(1,799)>=0);
    CHECK(finish_cpu_turn()&&t->units[1][1].card==488&&t->units[1][1].equip_bonus==0);

    CHECK(strategy_fixture(5,false));
    SzDuel_AddUnit(1,6,1,0,0);SzDuel_AddUnit(1,3,3,26,0);
    CHECK(finish_cpu_turn()&&t->units[1][1].x==6&&t->units[1][1].z==2&&(t->units[1][2].flags&8));
    CHECK(strategy_fixture(5,true));
    SzDuel_CalcSummonPower(1,DUEL_CALC_SET,12);
    CHECK(SzDuel_AddHand(1,533)>=0&&SzDuel_AddHand(1,1)>=0);
    CHECK(cpu_combo_snapshot(533,1,538,false));
    CHECK(finish_cpu_turn()&&t->units[1][1].card==538);

    CHECK(strategy_fixture(6,false));
    SzDuel_AddUnit(1,2,2,685,0);
    CHECK(SzDuel_AddGrave(1,60)>=0&&SzDuel_AddGrave(0,0)>=0);
    CHECK(finish_cpu_turn()&&t->units[1][1].card==0&&t->units[1][1].x==2&&t->units[1][1].z==2);
    CHECK(SzDuel_GetGraveCount(0)==0&&SzDuel_InqGrave(1,0)==60&&SzDuel_InqGrave(1,1)==685);
    CHECK(strategy_fixture(6,false));
    SzDuel_AddUnit(1,2,2,685,0);
    CHECK(SzDuel_AddGrave(0,26)>=0&&finish_cpu_turn());
    CHECK(t->units[1][6].active&&SzDuel_InqGrave(0,0)==26);

    CHECK(strategy_fixture(7,true)&&SzDuel_AddHand(1,805)>=0);
    CHECK(finish_cpu_turn()&&t->units[1][6].active&&t->units[1][6].card==805);

    CHECK(strategy_fixture(8,false));
    SzDuel_AddUnit(1,4,1,26,0);SzDuel_AddUnit(1,2,1,697,0);
    CHECK(finish_cpu_turn()&&t->units[1][1].x==5&&t->units[1][1].z==1);
    CHECK(t->units[1][6].x==1&&t->units[1][6].z==1);
    duel_frame(DOTR_START);
    CHECK(SzDuel_GetTurnOwner()==1&&finish_cpu_turn()&&t->terrain[8]==8);

    CHECK(strategy_fixture(9,false));
    SzDuel_AddUnit(1,2,2,189,0);SzDuel_AddUnit(1,1,1,695,0);
    CHECK(finish_cpu_turn()&&(t->units[1][1].flags&8)&&t->terrain[8]==6);
    puts("DOTR CAMPAIGN STRATEGIES PASS Weevil reserve and attack, Rex lanes, Keith flank, Ishtar patrol and guard, Necromancer revival threshold, Darkness trap, Labyrinth route and wall, Pegasus guard and Toon World");
    return 0;
}
static int campaign_opponent_test(void) {
    static const char *const maps[]={
        "0000000" "0000000" "0000000" "0000001" "0000000" "0100100" "0000000",
        "1111111" "1818181" "1818181" "1818181" "1818181" "1818181" "1111111"
    };
    u8 *backup=malloc(sizeof(dotr_profiles));
    CHECK(backup);
    memcpy(backup,dotr_profiles,sizeof(dotr_profiles));
    unsigned old_side=profileZeroSide;
    SzData_SetRoseFlag(0);
    for(unsigned match=0;match<2;++match) {
        unsigned arena=match?8:2,leader=match?434:397;
        SzData_SetupFromConstDeck(0,0);
        for(int i=1;i<=CAMPAIGN_DECK_CARDS;++i) {
            int card=SzData_GetConstDeck(1,i);
            CHECK(SzData_AddBag(0,0,card)&&SzData_PushDeck(0,1,card));
        }
        CHECK(SzData_AddBag(0,0,74)&&SzData_PushDeckLeader(0,1,74)&&SzData_SetCurrentDeck(0,1));
        campaign_map_restore(0,arena,0);
        for(unsigned i=0;i<40;++i)submitted_frame(0,0);
        CHECK(point_at(arena));
        submitted_frame(DOTR_CONFIRM,0);
        for(unsigned i=0;i<1200&&!practice_state()->requested;++i)story_frame();
        CHECK(practice_state()->requested&&practice_init());
        const tutorial_state_t *t=tutorial_state();
        const practice_state_t *p=practice_state();
        CHECK(t->live&&p->arena==arena&&t->units[0][0].card==74&&t->units[1][0].card==leader);
        CHECK(SzDuel_GetPlayer(0)==100&&SzDuel_GetPlayer(1)==(match?3:2));
        for(unsigned i=0;i<49;++i)CHECK(t->terrain[i]==maps[match][i]-'0');
        for(unsigned i=0;i<40;++i) {
            CHECK(p->deck[0][i]==(unsigned)SzData_GetConstDeck(1,i+1));
            CHECK(p->deck[1][i]==(unsigned)SzData_GetConstDeck(match?29:28,i+1));
        }
        for(unsigned i=0;i<240;++i)duel_frame(0);
        CHECK(!t->entry_pending&&SzDuel_GetTurnOwner()==0);
        duel_frame(DOTR_START);
        CHECK(SzDuel_GetTurnOwner()==1);
        CHECK(finish_cpu_turn()&&SzDuel_GetDeckCount(1)<40);
        unsigned deployed=0;
        for(unsigned i=1;i<11;++i)deployed+=t->units[1][i].active;
        CHECK(deployed>0);
        if(!match) {
            /* Isolate the synthetic direct attack from the live CPU's
             * defensive trap setup so this still tests the results route. */
            for(unsigned slot=6;slot<11;++slot)SzDuel_DelUnit(1,slot);
            const tutorial_unit_t *opponent=&t->units[1][0];
            int x=opponent->x,z=opponent->z,dx=0,dz=0;
            const int neighbors[][2]={{1,0},{-1,0},{0,1},{0,-1}};
            for(unsigned i=0;i<4&&!(dx||dz);++i) {
                int a=x+neighbors[i][0],b=z+neighbors[i][1];
                if(a<0||a>6||b<0||b>6)continue;
                bool empty=true;
                for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<11;++slot) {
                    const tutorial_unit_t *u=&t->units[side][slot];
                    if(u->active&&u->x==a&&u->z==b)empty=false;
                }
                if(empty) {dx=neighbors[i][0];dz=neighbors[i][1];}
            }
            CHECK(dx||dz);
            SzDuel_AddUnit(0,x+dx,z+dz,0,0);
            CHECK(SzDuel_SetPlayerCur(0,x+dx,z+dz));
            SzDuel_CalcLP(1,DUEL_CALC_SET,100);
            for(unsigned i=0;i<20;++i)duel_frame(0);
            duel_frame(DOTR_CONFIRM);CHECK(t->control==TUTORIAL_MOVE);
            duel_frame(dx>0?DOTR_LEFT:dx<0?DOTR_RIGHT:dz>0?DOTR_UP:DOTR_DOWN);
            for(unsigned i=0;i<20;++i)duel_frame(0);
            duel_frame(DOTR_CONFIRM);CHECK(t->control==TUTORIAL_BATTLE&&t->battle.leader);
            for(unsigned i=0;i<1200&&t->result_ticks<24;++i)duel_frame(0);
            CHECK(t->result==DUEL_PLAYER_WON&&t->battles==1&&SzDuel_GetLP(1)==0);
            for(unsigned i=0;i<t->rank_count+6&&!t->complete;++i)duel_frame(DOTR_CONFIRM);
            CHECK(t->complete);
        } else {
            duel_frame(DOTR_SURRENDER);
            for(unsigned i=0;i<12;++i)duel_frame(0);
            CHECK(t->control==TUTORIAL_SURRENDER&&t->surrender_slide==64);
            duel_frame(DOTR_LEFT);duel_frame(DOTR_CONFIRM);
            for(unsigned i=0;i<40;++i)duel_frame(0);
            CHECK(t->result==DUEL_OPPONENT_WON);
            for(unsigned i=0;i<t->rank_count+2&&!t->complete;++i)duel_frame(DOTR_CONFIRM);
            CHECK(t->complete);
        }
        practice_shutdown();CHECK(practice_resume_campaign());
        CHECK(SzData_GetCurrentDeck(0)==1&&SzData_GetLeader(0,1)==74);
        const campaign_map_t *m=campaign_map_state();
        unsigned old_routes=(1u<<2)|(1u<<8);
        CHECK(m->flow.phase==CAMPAIGN_FLOW_RESULT&&m->flow.scene==(match?209:303));
        for(unsigned i=0;i<120;++i)campaign_map_act(0,0);
        CHECK(m->flow.phase==CAMPAIGN_FLOW_RESULT&&!m->result_started&&!m->flow.defeated);
        campaign_map_frame_submitted(campaign_map_frame_token());
        for(unsigned i=0;i<400&&m->flow.phase!=CAMPAIGN_FLOW_ROUTE_READY;++i) {
            dialogue_act(DOTR_CONFIRM,DOTR_CONFIRM);
            submitted_frame(0,0);
        }
        CHECK(campaign_map_state()->flow.phase==CAMPAIGN_FLOW_ROUTE_READY);
        CHECK(m->flow.defeated==(match?0:1u<<2));
        CHECK(m->flow.selectable==(old_routes|(match?0:(1u<<3)|(1u<<5))));
        CHECK(m->flow.leader_place==arena);
        campaign_map_restore(0,arena,0);
        campaign_map_restore_progress((1u<<2)|(1u<<8),8);
        CHECK(m->flow.selectable==(old_routes|(1u<<3)|(1u<<5)|(1u<<6)|(1u<<9)));
        CHECK(m->flow.leader_place==8&&m->flow.defeated==old_routes);
        practice_reset();campaign_map_reset();
    }
    static const struct {unsigned arena,stage,deck,leader;} followups[]={
        {3,9,35,61},{4,8,34,190},{5,4,30,505},
        {6,7,33,300},{9,6,32,108},{10,5,31,80}
    };
    for(unsigned i=0;i<sizeof(followups)/sizeof(*followups);++i) {
        unsigned arena=followups[i].arena;
        SzData_SetupFromConstDeck(0,0);
        campaign_map_restore(0,arena,0);
        campaign_map_restore_progress((1u<<2)|(1u<<3)|(1u<<5)|(1u<<8),5);
        for(unsigned tick=0;tick<40;++tick)submitted_frame(0,0);
        CHECK(point_at(arena));
        submitted_frame(DOTR_CONFIRM,0);
        for(unsigned tick=0;tick<1200&&!practice_state()->requested;++tick)story_frame();
        CHECK(practice_state()->requested&&practice_init());
        const practice_state_t *p=practice_state();
        CHECK(p->arena==arena&&p->leader[1]==followups[i].leader);
        CHECK(SzDuel_GetPlayer(1)==(int)followups[i].stage);
        u8 terrain[DUEL_BOARD_CELLS];
        CHECK(duel_read_map(followups[i].stage,terrain));
        CHECK(memcmp(tutorial_state()->terrain,terrain,sizeof(terrain))==0);
        for(unsigned card=0;card<40;++card)
            CHECK(p->deck[1][card]==(unsigned)SzData_GetConstDeck(followups[i].deck,card+1));
        for(unsigned tick=0;tick<240;++tick)duel_frame(0);
        for(unsigned turn=0;turn<2;++turn) {
            duel_frame(DOTR_START);
            CHECK(SzDuel_GetTurnOwner()==1&&finish_cpu_turn());
        }
        CHECK(SzDuel_GetDeckCount(1)<40);
        practice_reset();campaign_map_reset();
    }
    CHECK(campaign_strategy_test()==0);
    memcpy(dotr_profiles,backup,sizeof(dotr_profiles));free(backup);
    SzData_SetRoseFlag(old_side);
    puts("DOTR CAMPAIGN DUEL TEST PASS retail fields and decks, AI turns, results, route unlocks and checkpoint restore");
    return 0;
}
#ifndef __DREAMCAST__
static bool finale_enter(unsigned arena,unsigned stage,unsigned deck,unsigned leader) {
    if(!point_at(arena))return false;
    submitted_frame(DOTR_CONFIRM,0);
    for(unsigned i=0;i<2600&&!practice_state()->requested;++i)story_frame();
    if(!practice_state()->requested||!practice_init())return false;
    const practice_state_t *p=practice_state();
    u8 terrain[49];
    if(p->arena!=arena||p->stage!=stage||p->leader[1]!=leader||
       SzDuel_GetPlayer(1)!=(int)stage||!duel_read_map(stage,terrain)||
       memcmp(terrain,tutorial_state()->terrain,sizeof(terrain)))return false;
    for(unsigned i=0;i<40;++i)
        if(p->deck[1][i]!=(unsigned)SzData_GetConstDeck(deck,1+i))return false;
    return true;
}
static bool finale_result(bool won) {
    const tutorial_state_t *t=tutorial_state();
    for(unsigned i=0;i<240;++i)duel_frame(0);
    duel_frame(DOTR_START);
    if(SzDuel_GetTurnOwner()!=1||!finish_cpu_turn())return false;
    SzDuel_CalcLP(won?1:0,DUEL_CALC_SET,0);
    for(unsigned i=0;i<120&&!t->complete;++i)duel_frame(DOTR_CONFIRM);
    if(!t->complete||t->result!=(won?DUEL_PLAYER_WON:DUEL_OPPONENT_WON))return false;
    practice_shutdown();
    return practice_resume_campaign();
}
static bool finale_until(campaign_flow_phase_t phase) {
    const campaign_flow_t *f=&campaign_map_state()->flow;
    for(unsigned i=0;i<7000&&f->phase!=phase;++i)story_frame();
    return f->phase==phase;
}
static int york_duels_test(void) {
    u8 *backup=malloc(sizeof(dotr_profiles));CHECK(backup);
    memcpy(backup,dotr_profiles,sizeof(dotr_profiles));
    unsigned old_side=profileZeroSide,old_count=campaign_deck_reincarnation_count();
    SzData_SetRoseFlag(0);SzData_SetupFromConstDeck(0,0);dialogue_resume_map(1,0,0);
    campaign_map_init(1);
    CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY));
    const campaign_flow_t *f=&campaign_map_state()->flow;
    static const unsigned arenas[]={12,13,14,16,18},leaders[]={394,157,272,476,151};
    for(unsigned index=0;index<sizeof(arenas)/sizeof(*arenas);++index) {
        unsigned arena=arenas[index],stage=11+index,prior=(1u<<index)-1;
        CHECK(f->selectable==(1u<<arena)&&f->defeated==prior);
        bool retry=index==0||arena==CAMPAIGN_YORK_MAKO;
        for(unsigned match=0;match<(retry?2u:1u);++match) {
            CHECK(point_at(arena));
            submitted_frame(DOTR_CONFIRM,0);
            CHECK(finale_until(CAMPAIGN_FLOW_EVENT)&&f->scene==10000+arena);
            for(unsigned i=0;i<500&&!practice_state()->requested;++i)story_frame();
            CHECK(practice_state()->requested&&practice_init());
            const practice_state_t *p=practice_state();
            CHECK(p->campaign_side==1&&p->arena==arena&&p->stage==stage&&p->leader[1]==leaders[index]);
            CHECK(SzDuel_GetPlayer(1)==(int)stage&&tutorial_has_model(p->leader[1]));
            u8 retail[DUEL_BOARD_CELLS];
            CHECK(duel_read_map(stage,retail));
            for(unsigned cell=0;cell<DUEL_BOARD_CELLS;++cell)
                CHECK(p->terrain[cell]==retail[DUEL_BOARD_CELLS-1-cell]);
            for(unsigned slot=0;slot<40;++slot) {
                CHECK(p->deck[1][slot]==(unsigned)SzData_GetConstDeck(stage+26,slot+1));
                if(p->deck[1][slot]<683)CHECK(tutorial_has_model(p->deck[1][slot]));
            }
            bool won=!retry||match;
            CHECK(finale_result(won)&&f->phase==CAMPAIGN_FLOW_RESULT&&f->scene==(won?301u:201u)+arena-12);
            unsigned arrival=arena;
            if(arena==CAMPAIGN_YORK_MAKO&&won) {
                CHECK(finale_until(CAMPAIGN_FLOW_SHIP_TRAVEL)&&f->route==5&&!f->leader_alpha);
                CHECK(!campaign_map_state()->result_rose_ticks);
                CHECK(finale_until(CAMPAIGN_FLOW_EVENT)&&f->scene==CAMPAIGN_YORK_LANDING&&f->ship.done);
                arrival=CAMPAIGN_YORK_BOULOGNE;
                CHECK(finale_until(CAMPAIGN_FLOW_ARRIVAL_REVEAL)&&f->to==arrival);
            }
            CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY)&&f->leader_place==arrival);
            CHECK(f->defeated==(prior|(won?1u<<index:0u)));
        }
        if(arena==CAMPAIGN_YORK_MAI) {
            CHECK(f->open_routes==7&&f->defeated==CAMPAIGN_YORK_BRITAIN_WON);
            CHECK(point_at(CAMPAIGN_YORK_DOCK));
            submitted_frame(DOTR_CONFIRM,0);
            CHECK(finale_until(CAMPAIGN_FLOW_EVENT)&&f->scene==CAMPAIGN_YORK_BOARDING);
            CHECK(finale_until(CAMPAIGN_FLOW_SHIP_TRAVEL)&&f->route==4&&!f->leader_alpha);
            CHECK(finale_until(CAMPAIGN_FLOW_EVENT)&&f->scene==CAMPAIGN_YORK_AT_SEA&&f->ship.done);
            CHECK(!practice_state()->requested&&!(f->reached&(1u<<CAMPAIGN_YORK_MAKO)));
            CHECK(finale_until(CAMPAIGN_FLOW_ARRIVAL_REVEAL)&&f->to==CAMPAIGN_YORK_MAKO);
            CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY)&&f->leader_place==CAMPAIGN_YORK_MAKO);
        }
    }
    CHECK(f->open_routes==15&&f->defeated==CAMPAIGN_YORK_DUELS);
    practice_reset();campaign_map_reset();
    memcpy(dotr_profiles,backup,sizeof(dotr_profiles));free(backup);
    SzData_SetRoseFlag(old_side);campaign_deck_set_reincarnation_count(old_count);
    puts("DOTR YORK DUELS PASS Tea through Joey, both crossings, retail fields, decks, models, CPU turns and loss/retry");
    return 0;
}
static int campaign_finale_test(void) {
    uint8_t *backup=malloc(sizeof(dotr_profiles));CHECK(backup);
    memcpy(backup,dotr_profiles,sizeof(dotr_profiles));
    unsigned old_side=profileZeroSide;
    SzData_SetRoseFlag(0);SzData_SetupFromConstDeck(0,0);dialogue_resume_map(0,0,0);
    CHECK(!campaign_lancaster_progress_valid(1u<<7));
    CHECK(!campaign_lancaster_progress_valid(CAMPAIGN_LANCASTER_REGULAR|CAMPAIGN_SETO_WON));
    CHECK(!campaign_lancaster_progress_valid((CAMPAIGN_LANCASTER_DUELS&~CAMPAIGN_SETO_WON)|CAMPAIGN_LANCASTER_CLEARED));
    CHECK(campaign_lancaster_progress_valid(CAMPAIGN_LANCASTER_PROGRESS));
    campaign_map_restore(0,10,0);
    campaign_map_restore_progress(CAMPAIGN_LANCASTER_REGULAR&~(1u<<10),10);
    const campaign_map_t *m=campaign_map_state();
    const campaign_flow_t *f=&m->flow;
    CHECK(!(f->selectable&(1u<<7)));
    CHECK(finale_enter(10,5,31,80)&&finale_result(true));
    CHECK(finale_until(CAMPAIGN_FLOW_EVENT)&&f->scene==11120);
    CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY)&&f->focus_phase==0&&(f->selectable&(1u<<7)));
    CHECK(!(f->selectable&(1u<<11))&&(f->open_routes&0x1c00)==0x1c00);
    CHECK(finale_enter(7,10,36,210)&&finale_result(false)&&f->scene==208);
    CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY)&&!(f->defeated&(1u<<7)));
    CHECK(finale_enter(7,10,36,210)&&finale_result(true)&&f->scene==308);
    CHECK(finale_until(CAMPAIGN_FLOW_EVENT)&&f->scene==11140);
    CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY)&&(f->selectable&(1u<<11)));
    CHECK(finale_enter(11,1,27,0)&&finale_result(false)&&f->scene==212);
    CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY)&&!(f->defeated&CAMPAIGN_SETO_WON));
    CHECK(finale_enter(11,1,27,0)&&finale_result(true)&&f->scene==312);
    CHECK(finale_until(CAMPAIGN_FLOW_EVENT)&&f->scene==11160);
    CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY)&&(f->defeated&CAMPAIGN_SETO_WON));
    campaign_map_restore(0,11,0);
    campaign_map_restore_progress(CAMPAIGN_LANCASTER_DUELS,11);
    CHECK(finale_enter(11,20,46,75)&&finale_result(false)&&f->scene==213);
    CHECK(finale_until(CAMPAIGN_FLOW_ROUTE_READY)&&!(f->defeated&CAMPAIGN_LANCASTER_CLEARED));
    CHECK(finale_enter(11,20,46,75)&&finale_result(true)&&f->scene==313);
    CHECK(finale_until(CAMPAIGN_FLOW_END_SAVE)&&f->defeated==CAMPAIGN_LANCASTER_PROGRESS&&m->final_save_prompt);
    submitted_frame(DOTR_CONFIRM,0);CHECK(m->save_status==CAMPAIGN_SAVE_PENDING);
    submitted_frame(0,0);CHECK(m->save_status==CAMPAIGN_SAVE_NO_VMU&&f->phase==CAMPAIGN_FLOW_END_SAVE);
    submitted_frame(DOTR_CANCEL,0);CHECK(f->phase==CAMPAIGN_FLOW_END_MOVIE);
    campaign_map_movie_done();
    submitted_frame(0,0);CHECK(f->phase==CAMPAIGN_FLOW_COMPLETE);
    campaign_map_restore(0,11,0);
    campaign_map_restore_progress(CAMPAIGN_LANCASTER_PROGRESS,11);
    CHECK(f->phase==CAMPAIGN_FLOW_ROUTE_READY&&f->defeated==CAMPAIGN_LANCASTER_PROGRESS);
    practice_reset();campaign_map_reset();dialogue_init();
    memcpy(dotr_profiles,backup,sizeof(dotr_profiles));free(backup);SzData_SetRoseFlag(old_side);
    puts("DOTR LANCASTER FINALE PASS last regular win, Bosworth, Richard, Seto, Manawyddan, retries, epilogue and ending save gate");
    return 0;
}
#endif
static int york_test(void) {
    const campaign_map_t *m=campaign_map_state();uint32_t before=profile_hash();
    campaign_map_init(1);CHECK(m->campaign && m->flow.phase==CAMPAIGN_FLOW_ROUTE_REVEAL);
    uint64_t early=campaign_map_frame_token();
    campaign_map_frame_submitted(early);CHECK(!m->flow.cinema_completed);
    for(unsigned i=0;i<16;++i)submitted_frame(DOTR_CONFIRM,DOTR_LEFT);
    CHECK(!m->cover && m->flow.focus_phase==0 && m->x==-35);
    /* With no submitted endpoint, timers alone cannot reveal/select. */
    for(unsigned i=0;i<100;++i)campaign_map_act(DOTR_CONFIRM,DOTR_RIGHT);
    CHECK(m->flow.focus_phase==2 && !m->flow.reached && !m->flow.cinema_completed);
    campaign_map_frame_submitted(early);CHECK(!m->flow.cinema_completed);
    campaign_map_frame_submitted(campaign_map_frame_token());CHECK(m->flow.cinema_completed==1);
    for(unsigned i=0;i<200;++i)campaign_map_act(DOTR_CONFIRM,DOTR_RIGHT);
    CHECK(m->flow.reached==(1u<<12) && m->destination_rise==256 && !m->flow.destination_visible);
    CHECK(m->flow.phase==CAMPAIGN_FLOW_ROUTE_REVEAL && !m->window);
    campaign_map_frame_submitted(campaign_map_frame_token());CHECK(m->flow.destination_visible);
    campaign_map_act(0,0);CHECK(m->flow.phase==CAMPAIGN_FLOW_ROUTE_READY && m->focus==12);
    for(unsigned i=0;i<20;++i)campaign_map_act(DOTR_CONFIRM,0);
    CHECK(m->window==256 && !m->window_presented && m->flow.phase==CAMPAIGN_FLOW_ROUTE_READY);
    campaign_map_frame_submitted(campaign_map_frame_token());CHECK(m->window_presented);
    float x=m->x,hand_x=m->hand_x;
    submitted_frame(DOTR_PAGE_NEXT,DOTR_RIGHT);CHECK(m->zoom==32&&m->x==x&&m->hand_x==hand_x+16);
    CHECK(point_at(12));
    campaign_map_act(DOTR_CONFIRM,0);CHECK(m->flow.phase==CAMPAIGN_FLOW_LEADER_TRAVEL && campaign_map_owns_cancel());
    for(unsigned i=0;i<100;++i)campaign_map_act(DOTR_CONFIRM,DOTR_LEFT);
    CHECK(m->flow.leader_step==1024 && !m->window && !m->flow.window_closed);
    CHECK(m->flow.phase==CAMPAIGN_FLOW_LEADER_TRAVEL);
    campaign_map_frame_submitted(campaign_map_frame_token());campaign_map_act(0,0);
    CHECK(m->flow.phase==CAMPAIGN_FLOW_EVENT&&m->flow.scene==10012&&campaign_map_owns_cancel());
    for(unsigned i=0;i<500&&m->flow.phase==CAMPAIGN_FLOW_EVENT;++i) {
        dialogue_act(DOTR_CONFIRM,DOTR_CONFIRM);
        submitted_frame(0,0);
    }
    CHECK(m->flow.phase==CAMPAIGN_FLOW_ENCOUNTER_READY && campaign_map_owns_cancel());
    campaign_encounter_t e;CHECK(campaign_flow_encounter(&m->flow,&e));
    CHECK(e.side==1&&e.arena==12&&e.stage==11&&e.menu3_deck==1011&&e.menu4_deck==1100);
    for(unsigned i=0;i<100;++i)submitted_frame(DOTR_CONFIRM|DOTR_START,0);
    CHECK(m->flow.phase==CAMPAIGN_FLOW_ENCOUNTER_READY && m->flow.reached==(1u<<12));
    submitted_frame(DOTR_CANCEL,0);
    CHECK(!campaign_map_owns_cancel() && m->flow.phase==CAMPAIGN_FLOW_ROUTE_READY && !m->window);
    CHECK(m->flow.leader.x==-35&&m->flow.leader.z==105&&m->destination_rise==256);
    for(unsigned i=0;i<13;++i)submitted_frame(0,0);
    CHECK(m->window==256 && m->window_presented);
    submitted_frame(DOTR_CONFIRM,0);CHECK(campaign_map_owns_cancel());
    submitted_frame(DOTR_CANCEL,0);CHECK(m->flow.phase==CAMPAIGN_FLOW_ROUTE_READY);
    uint64_t previous=campaign_map_frame_token();campaign_map_init(1);
    campaign_map_frame_submitted(previous);CHECK(!m->flow.cinema_completed && !m->flow.destination_visible);
    for(unsigned i=0;i<300;++i)submitted_frame(0,0);
    CHECK(m->flow.phase==CAMPAIGN_FLOW_ROUTE_READY && m->window_presented);
    CHECK(profile_hash()==before);campaign_map_reset();CHECK(!m->active&&!m->campaign&&!campaign_map_owns_cancel());
    campaign_map_frame_submitted(previous);CHECK(!m->flow.destination_visible);
    puts("DOTR YORK MAP TEST PASS: submitted-frame gates, reveal, selection, travel, encounter, cancel/retry, restart and profile preservation");
    return 0;
}
int campaign_map_selftest(void) {
    const campaign_map_t *m=campaign_map_state();
    uint32_t before=profile_hash(),pages=0;
    bool sailed_to_brest=false,sailed_to_milford=false;
    campaign_map_init(0);
    CHECK(m->active&&m->campaign&&!m->faction&&m->flow.phase==CAMPAIGN_FLOW_SHIP_PREPARE);
    for(unsigned i=0;i<6000&&!m->window_presented;++i) {
        const dialogue_state_t *w=dialogue_state();
        if(w->phase==DIALOGUE_TALK&&(w->scene==100||w->scene==11020)) {
            if(w->scene==11020&&w->talkStep==4)pages|=1u<<(w->talkPage-1);
            dialogue_act(w->talkStep==4?DOTR_CONFIRM:0,w->talkStep==4?DOTR_CONFIRM:0);
        }
        submitted_frame(m->flow.phase==CAMPAIGN_FLOW_BREST_WAIT?DOTR_CONFIRM:0,0);
        if(m->flow.phase==CAMPAIGN_FLOW_SHIP_TRAVEL) {
            sailed_to_brest|=m->flow.scene==100;
            sailed_to_milford|=m->flow.scene==101;
        }
    }
    CHECK(sailed_to_brest&&sailed_to_milford&&pages==0xffffff);
    CHECK(m->window_presented&&m->focus==2&&m->flow.selectable==((1u<<2)|(1u<<8)));
    float cx=m->hand_x,cy=m->hand_y,view_x=m->x,view_z=m->z;
    SzPad_SetAnalogInfo(0,2,(s8)240);
    submitted_frame(0,0);
    SzPad_SetAnalogInfo(0,2,(s8)128);
    CHECK(m->hand_x>cx&&m->x==view_x&&m->z==view_z);
    cx=m->hand_x;
    submitted_frame(DOTR_START,0);
    CHECK(m->hud_open&&m->hud_step==1&&m->panel==MAP_NO_ICON);
    for(unsigned i=1;i<8;++i)submitted_frame(0,0);
    CHECK(m->hover_icon==MAP_DECK);
    submitted_frame(DOTR_RIGHT,0);CHECK(m->hover_icon==MAP_SAVE);
    submitted_frame(DOTR_DOWN,0);CHECK(m->hover_icon==MAP_HELP);
    submitted_frame(DOTR_LEFT,0);CHECK(m->hover_icon==MAP_OPTIONS);
    submitted_frame(DOTR_CONFIRM,0);CHECK(m->panel==MAP_OPTIONS);
    for(unsigned i=0;i<8;++i)submitted_frame(0,0);
    submitted_frame(DOTR_LEFT,0);CHECK(m->option_bits&2);
    submitted_frame(DOTR_RIGHT,0);CHECK(!(m->option_bits&2));
    submitted_frame(DOTR_CANCEL,0);
    for(unsigned i=0;i<8;++i)submitted_frame(0,0);
    CHECK(m->panel==MAP_NO_ICON&&m->hover_icon==MAP_OPTIONS&&before==profile_hash());
    submitted_frame(DOTR_UP|DOTR_RIGHT,0);CHECK(m->hover_icon==MAP_SAVE);
    campaign_map_act(DOTR_CONFIRM,0);
    CHECK(m->save_status==CAMPAIGN_SAVE_CONFIRM&&!m->save_presented);
    submitted_frame(DOTR_CANCEL,0);CHECK(m->save_status==CAMPAIGN_SAVE_IDLE);
    submitted_frame(DOTR_CONFIRM,0);CHECK(m->save_status==CAMPAIGN_SAVE_CONFIRM);
    campaign_map_act(DOTR_CONFIRM,0);
    CHECK(m->save_status==CAMPAIGN_SAVE_PENDING&&!m->save_presented);
    campaign_map_act(0,0);CHECK(m->save_status==CAMPAIGN_SAVE_PENDING);
    campaign_map_frame_submitted(campaign_map_frame_token());
    submitted_frame(0,0);CHECK(m->save_status==CAMPAIGN_SAVE_NO_VMU);
    submitted_frame(DOTR_CONFIRM,0);CHECK(m->save_status==CAMPAIGN_SAVE_IDLE);
    submitted_frame(DOTR_CANCEL,0);
    for(unsigned i=1;i<8;++i)submitted_frame(0,0);
    CHECK(!m->hud_step&&!m->hud_open&&m->hand_x==cx&&m->hand_y==cy);
    CHECK(m->x==view_x&&m->z==view_z);
    for(unsigned i=0;i<2;++i) {
        unsigned place=i?8:2;
        CHECK(point_at(place)&&m->focus==place);
        submitted_frame(DOTR_CONFIRM,0);
        for(unsigned j=0;j<500&&m->flow.phase!=CAMPAIGN_FLOW_ENCOUNTER_READY;++j) {
            dialogue_act(DOTR_CONFIRM,DOTR_CONFIRM);
            submitted_frame(0,0);
        }
        campaign_encounter_t e;CHECK(campaign_flow_encounter(&m->flow,&e)&&e.arena==place&&e.stage==(i?3:2)&&e.menu4_deck==1000+e.stage);
        submitted_frame(DOTR_CANCEL,0);
        for(unsigned j=0;j<13;++j)submitted_frame(0,0);
    }
    CHECK(before==profile_hash());
    campaign_map_reset();dialogue_init();
    CHECK(york_test()==0);
    CHECK(deck_test()==0);
    CHECK(campaign_opponent_test()==0);
#ifndef __DREAMCAST__
    CHECK(campaign_face_down_test()==0);
    CHECK(york_duels_test()==0);
    CHECK(campaign_finale_test()==0);
    CHECK(collection_rewards_test()==0);
#endif
    puts("DOTR MAP TEST PASS: both crossings, 24 Brest pages, both destination hit tests, free hand, four HUD slots and Save submission gate");return 0;
}
