#include "dialogue.h"
#include "campaign_scene.h"
#include "profile.h"
#include "practice.h"
#include "dialogue_data.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do {if(!(x)){printf("DOTR DIALOGUE TEST FAIL line=%d: %s\n",__LINE__,#x);return 1;}}while(0)
static void press(unsigned buttons) {dialogue_act(buttons,buttons);}
static int effect_test(void) {
    c401_quad_t q,first;
    c401_init(401);CHECK(c401_active()&&!c401_quad(0,&q));
    for(unsigned f=1;f<=113;++f) {
        c401_tick();
        unsigned count=0;
        for(unsigned i=0;i<1024;++i)if(c401_quad(i,&q)) {
            ++count;
            for(unsigned k=0;k<4;++k)CHECK(isfinite(q.x[k])&&isfinite(q.y[k])&&isfinite(q.z[k])&&q.y[k]>=0&&q.y[k]<=800&&q.u[k]>=0&&q.u[k]<=1&&q.v[k]>=0&&q.v[k]<=1);
        }
        unsigned expected=f<=16||f>80?0:f<32?(f-16)*64:1024;
        CHECK(count==expected);
        CHECK(c401_flash_alpha()==(f>=32&&f<=80?(80-f)*255/48:0));
        CHECK(c401_light_intensity()>=0 && c401_light_intensity()<=1);
        if(f==31)CHECK(c401_light_intensity()==1);
        if(f==80)CHECK(c401_light_intensity()==0);
        if(f==17) {CHECK(c401_quad(0,&first));CHECK(!c401_quad(1024,&q));}
    }
    CHECK(!c401_active());
    c401_init(401);for(int i=0;i<17;++i)c401_tick();CHECK(c401_quad(0,&q));CHECK(memcmp(&q,&first,sizeof(q))==0);
    c401_reset();CHECK(!c401_active()&&!c401_quad(0,&q));return 0;
}
static int finish_scene(unsigned scene,unsigned pages) {
    const dialogue_state_t *w=dialogue_state();
    unsigned kaiba=0,simon=0;
    for(unsigned page=1;page<=pages;++page) {
        for(unsigned f=0;f<250 && w->talkStep!=4;++f)press(0);
        CHECK(w->phase==DIALOGUE_TALK && w->scene==scene && w->talkPage==(int)page && w->talkStep==4);
        CHECK(w->talkSpeaker==2 || w->talkSpeaker==3);
        if(w->talkSpeaker==3)++kaiba;else ++simon;
        CHECK(w->eventPictureZoom>=-100 && w->eventPictureZoom<=100);
        if(scene==10080) {
            CHECK(dialogue_wants_kaiba() && !dialogue_wants_cards());
            CHECK(w->duelistSlide[0]==(page<4?0:1024) && w->duelistSlide[1]==1024);
            if(page<=2)CHECK(w->talkSpeaker==3 && w->eventPictureZoom==0);
            if(page==3)CHECK(w->talkSpeaker==2 && w->eventPictureZoom==100);
            if(page>=4)CHECK(w->eventPictureZoom==(w->talkSpeaker==3?-100:100));
        }
        if(scene==10090)CHECK(w->talkSpeaker==(page==3?2:3));
        if(scene==11000 || scene==12000) {
            CHECK(w->route_selected && w->route_scene==scene && dialogue_wants_kaiba());
            CHECK(w->talkSpeaker==(scene==12000 && page==4?2:3));
            CHECK(w->duelistSlide[0]==1024);
            CHECK(w->duelistSlide[1]==(scene==12000 && page>=5?0:1024));
            CHECK(w->eventPictureZoom==(w->talkSpeaker==3?-100:100));
            if(scene==12000 && page<4)CHECK(w->picture_fade_state==0);
            if(scene==12000 && page>=5)CHECK(w->picture_fade_state==5 && w->picture_fade_ticks==50);
        }
        press(0);CHECK(w->talkPage==(int)page && w->talkStep==4);
        press(DOTR_CONFIRM);
        for(unsigned f=0;f<250 && w->phase==DIALOGUE_TALK && w->scene==scene && w->talkPage==(int)page;++f)press(0);
    }
    if(scene==10080)CHECK(kaiba==41 && simon==21);
    if(scene==10090)CHECK(kaiba==3 && simon==1);
    return 0;
}
static int finish_departure(unsigned scene,unsigned pages) {
    const dialogue_state_t *w=dialogue_state();
    unsigned serial=dotr_profile_text_epoch(),deck=w->selected_deck,leader=w->leader;
    CHECK(finish_scene(scene,pages)==0);
    CHECK(w->phase==DIALOGUE_DEPART && !w->talkStep && !w->talkPage);
    CHECK(!w->duelistSlide[0] && !w->duelistSlide[1] && !w->departure_cover && !w->map_scene);
    CHECK(!w->picture_fade_state && !w->picture_fade_ticks);
    /* Input cannot shorten the fade or change the committed branch. */
    for(unsigned i=1;i<=16;++i) {
        press(DOTR_START|DOTR_CONFIRM|DOTR_UP|DOTR_DOWN);
        CHECK(w->phase==DIALOGUE_DEPART && w->departure_cover==i*256 && !w->map_scene);
    }
    press(0);
    CHECK(w->phase==DIALOGUE_NEXT && w->map_scene==100 && !dialogue_wants_kaiba());
    CHECK(campaign_scene()->scene==100 && campaign_scene()->camera_mode==0 && campaign_scene()->step==12);
    CHECK(!c400_active() && !c401_active());
    for(unsigned i=0;i<60;++i) {campaign_scene_tick(true);press(DOTR_START|DOTR_CONFIRM);}
    CHECK(w->phase==DIALOGUE_NEXT && w->route_scene==scene && w->map_scene==100);
    CHECK(w->selected_deck==deck && w->leader==leader && w->deck_applied);
    CHECK(dotr_profile_text_epoch()==serial);
    return 0;
}
int dialogue_selftest(void) {
    CHECK(effect_test()==0);
    dotr_profile_init(1);dialogue_init();campaign_scene_init();
    press(DOTR_CONFIRM);CHECK(dialogue_state()->phase==DIALOGUE_WAIT);
    for(unsigned f=0;f<600;++f) {campaign_scene_tick(true);press(0);}
    const dialogue_state_t *w=dialogue_state();
    for(unsigned page=1;page<=8;++page) {
        for(unsigned f=0;f<250&&w->talkStep!=4;++f)press(0);
        CHECK(w->phase==DIALOGUE_TALK&&w->talkPage==(int)page&&w->talkStep==4);
        for(unsigned f=0;f<30;++f)press(0);
        CHECK(w->talkPage==(int)page&&w->talkStep==4);
        press(DOTR_CONFIRM);CHECK(w->talkStep!=4);
        if(page<8) {press(DOTR_CONFIRM);CHECK(w->talkPage==(int)page);}
    }
    for(unsigned f=0;f<200&&w->phase!=DIALOGUE_NAME;++f)press(0);
    CHECK(w->phase==DIALOGUE_NAME&&w->bar==0&&w->table==2);
    press(DOTR_CANCEL|DOTR_START);CHECK(w->length==0&&w->phase==DIALOGUE_NAME);
    press(DOTR_START);CHECK(w->phase==DIALOGUE_NAME);
    press(DOTR_LEFT|DOTR_UP);CHECK(w->column==14&&w->row==5);
    press(DOTR_RIGHT|DOTR_DOWN);CHECK(w->column==0&&w->row==0);
    press(DOTR_PAGE_NEXT);CHECK(w->table==0);
    press(DOTR_PAGE_PREV);CHECK(w->table==2);
    for(unsigned i=0;i<12;++i) {
        press(DOTR_CONFIRM);CHECK(w->typing==5&&w->length==i);
        for(unsigned f=0;f<5;++f)press(0);
        CHECK(w->length==i+1);
    }
    press(DOTR_CONFIRM);CHECK(w->length==12&&!w->typing);
    press(DOTR_CANCEL);CHECK(w->length==11&&w->name[11]==dialogue_name_code(0,21));
    for(unsigned i=0;i<10;++i)press(DOTR_CANCEL);
    CHECK(w->length==1);
    unsigned expected=(w->name[0]+11*dialogue_name_code(0,21))&15;
    press(DOTR_START);
    CHECK(w->phase==DIALOGUE_CLOSE_NAME&&w->deck_set==expected);
    CHECK(StringBlob[0]==w->name[0]&&StringBlob[1]==0x2002&&StringBlob[2]==(w->name[0]|0x8000));
    for(unsigned i=1;i<12;++i)CHECK(StringBlob[i+2]==dialogue_name_code(0,21));
    for(unsigned i=0;i<3;++i)CHECK(w->deck_choices[i]<32);
    for(unsigned f=0;f<33;++f)press(0);
    CHECK(w->scene==10041&&w->phase==DIALOGUE_TALK&&w->bar==128&&campaign_scene()->camera_mode==3);
    CHECK(finish_scene(10041,15)==0);CHECK(finish_scene(10050,8)==0);
    CHECK(w->phase==DIALOGUE_PRACTICE&&!w->deck_applied);
    for(unsigned f=0;f<17;++f) {press(DOTR_START|DOTR_DOWN);CHECK(w->phase==DIALOGUE_PRACTICE&&w->choice==0&&!w->window_closing);}
    CHECK(w->window_open==100);
    press(DOTR_START);CHECK(w->window_closing);
    for(unsigned f=0;f<17;++f)press(DOTR_DOWN|DOTR_START);
    CHECK(w->phase==DIALOGUE_PRACTICE_PENDING&&w->choice==0&&practice_state()->requested);
    press(DOTR_CANCEL|DOTR_START);CHECK(w->phase==DIALOGUE_PRACTICE_PENDING&&practice_state()->requested);
    practice_reset();dialogue_practice_return();
    CHECK(w->scene==10060);
    CHECK(finish_scene(10060,7)==0);CHECK(finish_scene(10070,2)==0);
    CHECK(w->phase==DIALOGUE_DECK&&dialogue_wants_cards()&&!w->deck_applied);
    CHECK(w->deck_slide[0]==0&&w->deck_slide[1]==-100&&w->deck_slide[2]==-200);
    for(unsigned f=0;f<17;++f)press(DOTR_START);
    CHECK(w->window_open==100&&!w->deck_phase&&!w->deck_applied);
    for(unsigned f=0;f<17;++f)press(DOTR_START);
    CHECK(w->deck_phase==1&&w->deck_sound==7&&!w->deck_applied);
    CHECK(w->deck_slide[0]==100&&w->deck_slide[1]==100&&w->deck_slide[2]==100);
    press(DOTR_LEFT|DOTR_START);CHECK(w->turn&&!w->deck_applied);
    for(unsigned f=0;f<4;++f)press(0);
    CHECK(w->choice==2&&!w->turn);
    press(DOTR_RIGHT);for(unsigned f=0;f<4;++f)press(0);CHECK(w->choice==0);
    press(DOTR_RIGHT);for(unsigned f=0;f<4;++f)press(0);CHECK(w->choice==1);
    unsigned deck=w->deck_choices[1];press(DOTR_START);
    CHECK(w->window_closing&&w->deck_phase==2&&!w->deck_applied);
    for(unsigned f=0;f<49;++f)press(DOTR_LEFT|DOTR_START);
    CHECK(w->deck_phase==2&&w->choice==1&&w->window_open==100&&!w->deck_applied);
    press(0);CHECK(w->deck_phase==3&&w->deck_slide[2]==94&&!w->deck_applied);
    for(unsigned f=0;f<16;++f)press(DOTR_START);
    CHECK(w->scene==10071&&w->deck_applied&&w->selected_deck==deck);
    CHECK(SzData_GetLeader(0,0)==(gSzData_ConstDeck[deck][0]&4095));
    CHECK(SzData_GetDeckCount(0,0)==40&&SzData_GetDeckCost(0,0)==dialogue_deck_costs[deck]);
    CHECK(finish_scene(10071,1)==0);CHECK(w->scene==10080 && w->phase==DIALOGUE_TALK);
    CHECK(finish_scene(10080,62)==0);CHECK(finish_scene(10090,4)==0);
    CHECK(w->phase==DIALOGUE_FACTION && w->choice==1 && !w->route_selected);
    press(DOTR_UP|DOTR_START);CHECK(w->phase==DIALOGUE_FACTION && w->choice==0 && !w->route_selected);
    press(DOTR_CONFIRM);CHECK(w->phase==DIALOGUE_FACTION);
    press(DOTR_START);CHECK(w->phase==DIALOGUE_TALK && w->scene==12000 && w->route_selected);
    CHECK(w->faction==1 && w->route_scene==12000 && w->route_entry==2);
    CHECK(finish_departure(12000,23)==0);
    unsigned serial=dotr_profile_text_epoch();press(DOTR_START|DOTR_CONFIRM);
    CHECK(dotr_profile_text_epoch()==serial);
    press(DOTR_DOWN|DOTR_START);
    CHECK(w->faction==1 && w->route_scene==12000 && w->route_entry==2 && w->choice==0);
    for(unsigned i=0;i<17;++i) {
        SzData_SetupFromConstDeck(0,i);
        CHECK(SzData_GetLeader(0,0)==dialogue_deck_leaders[i]);
        CHECK(SzData_GetDeckCount(0,0)==40&&SzData_GetDeckCost(0,0)==dialogue_deck_costs[i]);
    }
    dialogue_init();campaign_scene_init();CHECK(w->phase==DIALOGUE_WAIT&&w->talkPage==0&&!w->length&&w->bar==128&&!w->route_selected);
    /* Replay normal transitions to the other branch, without mutating state. */
    for(unsigned f=0;f<20000 && w->phase!=DIALOGUE_FACTION;++f) {
        if(w->phase==DIALOGUE_WAIT) {campaign_scene_tick(true);press(0);}
        else if(w->phase==DIALOGUE_TALK)press(w->talkStep==4?DOTR_CONFIRM:0);
        else if(w->phase==DIALOGUE_NAME) {
            if(!w->length) {press(DOTR_CONFIRM);for(unsigned k=0;k<5;++k)press(0);}
            else press(DOTR_START);
        } else if(w->phase==DIALOGUE_PRACTICE) {
            if(w->window_open<100||w->window_closing)press(0);
            else {press(DOTR_DOWN);press(DOTR_START);}
        }
        else if(w->phase==DIALOGUE_DECK)press(DOTR_START);
        else press(0);
    }
    CHECK(w->phase==DIALOGUE_FACTION && w->choice==1 && !w->route_selected);
    press(DOTR_START);CHECK(w->phase==DIALOGUE_TALK && w->scene==11000 && w->route_selected);
    CHECK(w->faction==0 && w->route_scene==11000 && w->route_entry==0);
    CHECK(finish_departure(11000,5)==0);
    dialogue_init();CHECK(!w->route_selected && !w->route_scene && !w->map_scene && !w->departure_cover && !dialogue_wants_kaiba());
    puts("DOTR DIALOGUE TEST PASS: C401 lifetime/geometry, 135 page gates, alternating speakers, name/stutter data, York/Lancaster departures, scene100 handoff, all 17 decks, restart");
    return 0;
}
