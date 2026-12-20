/* Native campaign introduction and 11000/12000 departures, through the
 * scene100 map handoff. The map and duel providers remain separate work. */
#include "dialogue.h"
#include "practice.h"
#include "campaign_scene.h"
#include "campaign_map.h"
#include "profile.h"
#include "dialogue_data.h"
#include <assert.h>
#include <string.h>
static dialogue_state_t state;
static unsigned resume_stonehenge_music;
u16 dialogue_name_code(unsigned table,unsigned cell) {
    return table<3 && cell<90?dialogue_name_codes[table][cell]:0;
}
static void dialogue_pick(void) {
    state.talkSpeaker=dialogue_speakers[dialogue_message_index()];
    if(state.scene!=11020)state.unk53B5=1;
    if(state.scene==100||state.talkSpeaker==0)state.unk53B4=state.unk53B5=0;
    if(state.scene==11020) {
        if(state.talkSpeaker==3)state.unk53B4=1;
        else state.unk53B5=1;
    }
    if(state.scene==10080 && state.talkPage>=4)state.unk53B4=1;
    if(state.scene==10090)state.unk53B4=1;
    if(state.scene==12000 && state.talkPage>=5)state.unk53B5=0;
    platform_event("DIALOGUE_PAGE",state.talkPage);
}
static void begin_scene(unsigned scene) {
    if(scene==10040)platform_music(25,1);
    if(scene==10080)platform_music(26,0);
    if(scene==10090)platform_music(26,!resume_stonehenge_music);
    if(scene!=10040&&scene!=100&&scene!=11020)campaign_scene_dialogue(scene);
    state.window_open=0;state.window_closing=false;
    state.scene=scene;state.phase=DIALOGUE_TALK;state.talkStep=1;state.talkPage=1;
    switch(scene) {
    case 10040:state.message_base=0;state.talkMessageCount=8;break;
    case 10041:state.message_base=8;state.talkMessageCount=15;break;
    case 10050:state.message_base=23;state.talkMessageCount=8;break;
    case 10060:state.message_base=31;state.talkMessageCount=7;break;
    case 10070:state.message_base=38;state.talkMessageCount=2;break;
    case 10071:state.message_base=40;state.talkMessageCount=1;break;
    case 10080:state.message_base=41;state.talkMessageCount=62;break;
    case 10090:state.message_base=103;state.talkMessageCount=4;break;
    case 11000:state.message_base=107;state.talkMessageCount=5;break;
    case 12000:state.message_base=112;state.talkMessageCount=23;break;
    case 100:state.message_base=DIALOGUE_BREST_LANDING_INDEX;state.talkMessageCount=1;break;
    case 11020:
        state.message_base=DIALOGUE_BREST_LANDING_INDEX+1;state.talkMessageCount=24;
        state.unk53B4=state.unk53B5=0;
        memset(state.duelistSlide,0,sizeof(state.duelistSlide));
        memset(state.duelistState,0,sizeof(state.duelistState));
        break;
    default:assert(false);
    }
    platform_event("DIALOGUE_SCENE",scene);dialogue_pick();
}
void dialogue_begin_map_story(unsigned scene) {
    assert(scene==100||scene==11020);
    begin_scene(scene);
}
static bool map_result_scene(unsigned scene) {
    return scene>=200&&scene<400;
}
static const uint16_t *map_event(unsigned scene) {
    for(unsigned i=0;i<sizeof(dialogue_map_events)/sizeof(*dialogue_map_events);++i)
        if(dialogue_map_events[i][0]==scene)return dialogue_map_events[i];
    return NULL;
}
void dialogue_begin_map_event(unsigned scene) {
    const uint16_t *event=map_event(scene);assert(event);
    state.scene=scene;state.phase=DIALOGUE_TALK;
    state.message_base=event[1];state.talkMessageCount=event[2];
    state.talkPage=1;state.talkStep=1;
    state.unk53A0=0;state.unk53B4=state.unk53B5=0;
    memset(state.unk5380,0,sizeof(state.unk5380));
    platform_event("DIALOGUE_SCENE",scene);dialogue_pick();
}
unsigned dialogue_map_speaker(void) {
    if(!map_event(state.scene)||state.phase!=DIALOGUE_TALK)return 0;
    return dialogue_event_speakers[dialogue_message_index()-dialogue_map_events[0][1]];
}
void dialogue_begin_map_result(unsigned scene,unsigned side) {
    unsigned first=side?DIALOGUE_YORK_RESULT_INDEX:0;
    unsigned end=side?sizeof(dialogue_map_results)/sizeof(*dialogue_map_results):DIALOGUE_YORK_RESULT_INDEX;
    for(unsigned i=first;i<end;++i) {
        const uint16_t *result=dialogue_map_results[i];
        if(result[0]!=scene)continue;
        state.scene=scene;state.phase=DIALOGUE_TALK;
        state.message_base=result[1];state.talkMessageCount=result[2];
        state.talkPage=1;state.talkStep=1;
        platform_event("DIALOGUE_SCENE",scene);dialogue_pick();return;
    }
    assert(!"invalid map result");
}
static void restore_player(unsigned deck,unsigned completed_factions) {
    dialogue_init();
    state.selected_deck=deck;state.deck_applied=true;
    state.completed_factions=completed_factions;
    state.leader=SzData_GetLeader(0,SzData_GetCurrentDeck(0));
    for(unsigned i=0;i<12;++i) {
        u16 glyph=StringBlob[i+2];
        state.name[state.length++]=glyph&0x3fff;
        if(glyph&0x8000)break;
    }
}
void dialogue_resume_map(unsigned faction,unsigned deck,unsigned completed_factions) {
    restore_player(deck,completed_factions);
    state.phase=DIALOGUE_NEXT;state.map_scene=100;
    state.faction=faction;state.route_scene=faction?12000:11000;state.route_selected=true;
}
void dialogue_resume_allegiance(unsigned deck,unsigned completed_factions) {
    assert(completed_factions==1||completed_factions==2);
    restore_player(deck,completed_factions);
    resume_stonehenge_music=26;
    begin_scene(10090);
}
unsigned dialogue_message_index(void) {return state.message_base+state.talkPage-1;}
bool dialogue_wants_cards(void) {return state.scene==10070 || state.scene==10071;}
bool dialogue_wants_kaiba(void) {return state.scene>=10080 && state.phase!=DIALOGUE_NEXT;}
void dialogue_init(void) {
    resume_stonehenge_music=0;
    memset(&state,0,sizeof(state));state.bar=128;state.table=2;state.scene=10040;
    for(unsigned i=0;i<12;++i)state.name[i]=dialogue_name_code(0,21);
}
void dialogue_practice_return(void) {
    /* TkCamp_Init resumes Stonehenge at event 10060 after practice ends. */
    platform_music(25,0);
    resume_stonehenge_music=25;
    begin_scene(10060);
}
const dialogue_state_t *dialogue_state(void) {return &state;}
static void name_act(unsigned pressed) {
    dialogue_state_t *w=&state;
    if(w->typing) {
        if(--w->typing==0)w->name[w->length++]=dialogue_name_code(w->picked_table,w->picked_cell);
        return;
    }
    if(pressed&(DOTR_UP|DOTR_DOWN|DOTR_LEFT|DOTR_RIGHT|DOTR_PAGE_PREV|DOTR_PAGE_NEXT))SzSound_PlaySE(0,3);
    if(pressed&DOTR_UP)w->row=(w->row+5)%6;
    if(pressed&DOTR_DOWN)w->row=(w->row+1)%6;
    if(pressed&DOTR_LEFT)w->column=(w->column+14)%15;
    if(pressed&DOTR_RIGHT)w->column=(w->column+1)%15;
    if(pressed&DOTR_PAGE_PREV)w->table=(w->table+2)%3;
    if(pressed&DOTR_PAGE_NEXT)w->table=(w->table+1)%3;
    if(pressed&DOTR_CANCEL) {
        SzSound_PlaySE(0,5);
        if(w->length)w->name[--w->length]=dialogue_name_code(0,21);
        return;
    }
    if((pressed&DOTR_CONFIRM) && w->length<12) {
        SzSound_PlaySE(0,4);w->typing=5;w->picked_table=w->table;w->picked_cell=w->row*15+w->column;
        return;
    }
    if((pressed&DOTR_START) && w->length) {
        SzSound_PlaySE(0,1);
        u16 encoded[12];memcpy(encoded,w->name,sizeof(encoded));encoded[w->length-1]|=0x8000;
        assert(dotr_profile_set_name(encoded,w->length));
        /* Retail keeps the untyped blank slots as well as the end marker. */
        memcpy(StringBlob+2,encoded,sizeof(encoded));StringBlob[0]=w->name[0];StringBlob[1]=DIALOGUE_NAME_SEPARATOR;
        unsigned sum=0;for(unsigned i=0;i<12;++i)sum+=encoded[i]%16;
        w->deck_set=sum&15;
        for(unsigned i=0;i<3;++i)w->deck_choices[i]=(dialogue_deck_sets[w->deck_set]>>(5*i))&31;
        w->phase=DIALOGUE_CLOSE_NAME;
        platform_event("CAMPAIGN_NAME_LENGTH",w->length);
        platform_event("CAMPAIGN_STARTER_SET",w->deck_set);
        for(unsigned i=0;i<3;++i)platform_event("CAMPAIGN_STARTER_CHOICE",w->deck_choices[i]);

    }
}
void dialogue_act(unsigned pressed,unsigned held) {
    dialogue_state_t *w=&state;++w->frame;
    if(resume_stonehenge_music) {
        platform_music(resume_stonehenge_music,1);
        resume_stonehenge_music=0;
    }
    if(w->phase==DIALOGUE_WAIT) {
        if(campaign_scene()->step!=11 || c401_active())return;
        begin_scene(10040);
    }
    if(w->phase==DIALOGUE_CLOSE_NAME) {
        if(w->window_open) {w->window_open=w->window_open>6?w->window_open-6:0;return;}
        w->bar+=8;if(w->bar>=128) {w->bar=128;begin_scene(10041);}return;
    }
    if(w->phase==DIALOGUE_PRACTICE_PENDING)return;
    if(w->phase==DIALOGUE_PRACTICE) {
        if(w->window_closing) {
            w->window_open=w->window_open>6?w->window_open-6:0;
            if(!w->window_open) {
                w->window_closing=false;
                if(w->choice==0) {w->phase=DIALOGUE_PRACTICE_PENDING;practice_request();platform_event("CAMPAIGN_PRACTICE_REQUEST",10050);}
                else begin_scene(10060);
            }
            return;
        }
        if(w->window_open<100) {w->window_open+=6;if(w->window_open>100)w->window_open=100;return;}
        if(pressed&DOTR_UP) {if(w->choice)SzSound_PlaySE(0,3);w->choice=0;}
        if(pressed&DOTR_DOWN) {if(!w->choice)SzSound_PlaySE(0,3);w->choice=1;}
        if((pressed&DOTR_START) && !(held&(DOTR_UP|DOTR_DOWN))) {
            SzSound_PlaySE(0,1);
            w->window_closing=true;
        }
        return;
    }
    if(w->phase==DIALOGUE_DECK) {
        /* Taku_DECK_CARD_DISP: staggered card entrance, then an ordered exit.
         * Run once on the campaign logic clock, never as a draw side effect. */
        if(w->window_open<100&&!w->window_closing) {
            w->window_open+=6;if(w->window_open>100)w->window_open=100;
            return;
        }
        if(w->deck_phase==0) {
            for(unsigned i=0;i<3;++i) {
                w->deck_slide[i]+=18;
                if(w->deck_slide[i]>0&&!(w->deck_sound&(1u<<i))) {
                    SzSound_PlaySE(0,9);w->deck_sound|=1u<<i;
                }
                if(w->deck_slide[i]>=100) {
                    w->deck_slide[i]=100;w->deck_done=i;
                    if(i==2)w->deck_phase=1;
                }
            }
            return;
        }
        if(w->window_closing) {
            for(unsigned i=0;i<2;++i) {
                w->deck_slide[i]+=6;
                if(w->deck_slide[i]>=400) {w->deck_slide[i]=400;if(w->deck_phase<3)w->deck_phase=3;}
            }
            if(w->deck_phase>=3) {
                w->window_open=w->window_open>6?w->window_open-6:0;
                w->deck_slide[2]-=6;
                if(w->deck_slide[2]<=0) {w->deck_slide[2]=0;w->deck_phase=4;}
            }
            if(w->deck_phase!=4||w->window_open)return;
            w->selected_deck=w->deck_choices[w->choice];assert(w->selected_deck<17);
            SzData_SetupFromConstDeck(0,w->selected_deck);
            w->leader=SzData_GetLeader(0,SzData_GetCurrentDeck(0));
            assert(w->leader==dialogue_deck_leaders[w->selected_deck]);w->deck_applied=true;
            platform_event("CAMPAIGN_STARTER_APPLIED",w->selected_deck);
            platform_event("CAMPAIGN_STARTER_LEADER",w->leader);
            begin_scene(10071);return;
        }
        if(!w->turn) {
            if(pressed&DOTR_RIGHT) {w->turn=1;SzSound_PlaySE(0,9);}
            else if(pressed&DOTR_LEFT) {w->turn=2;SzSound_PlaySE(0,9);}
        }
        if(w->turn) {
            if(++w->turn_ticks==5) {w->choice=(w->choice+(w->turn==1?1:2))%3;w->turn=0;w->turn_ticks=0;}
            return;
        }
        /* Taku_Camp_Act scene 0x2756 confirms with SYSTEM0 cue 1. */
        if(pressed&DOTR_START) {SzSound_PlaySE(0,1);w->window_closing=true;w->deck_phase=2;}
        return;
    }
    if(w->phase==DIALOGUE_OPEN_NAME) {
        if(w->bar>=8)w->bar-=8;
        if(!w->bar) {
            w->window_open+=6;if(w->window_open>=100) {w->window_open=100;w->phase=DIALOGUE_NAME;platform_event("CAMPAIGN_NAME_ENTRY",10040);}
        }
        return;
    }
    if(w->phase==DIALOGUE_NAME) {name_act(pressed);return;}
    if(w->phase==DIALOGUE_FACTION) {
        const unsigned direction=pressed&(DOTR_UP|DOTR_DOWN);
        if(direction) {
            if(w->completed_factions)SzSound_PlaySE(0,6);
            else {
                unsigned choice=(direction&DOTR_DOWN)!=0;
                if(choice!=w->choice)SzSound_PlaySE(0,3);
                w->choice=choice;
            }
        }
        if((pressed&DOTR_START) && !(held&(DOTR_UP|DOTR_DOWN))) {
            SzSound_PlaySE(0,1);
            /* tkcamp scene10090 writes campaignState side, scene and entry. */
            w->faction=w->choice==0?1:0;
            w->route_scene=w->choice==0?12000:11000;
            w->route_entry=w->choice==0?2:0;w->route_selected=true;
            platform_event("CAMPAIGN_FACTION",w->faction);
            platform_event("CAMPAIGN_ROUTE_ENTRY",w->route_entry);
            begin_scene(w->route_scene);
        }
        return;
    }
    if(w->phase==DIALOGUE_DEPART) {
        /* Taku_Camp_Clouds state22: 0x100 per frame to 0x1000.
         * Present the fully black frame before retiring the scene resources. */
        if(w->departure_cover<4096)w->departure_cover+=256;
        else {
            w->map_scene=100;w->phase=DIALOGUE_NEXT;
            campaign_scene_map_entry();
            campaign_map_init(w->faction);
            platform_event("CAMPAIGN_MAP_ENTRY",w->map_scene);
        }
        return;
    }
    if(w->phase!=DIALOGUE_TALK)return;
    /* York's event-picture disappearance runs for 50 frames, independent of
     * confirmation. Preserve its completion gate; the large event pictures
     * themselves are not yet rendered by this native Stonehenge provider. */
    if(w->scene==12000) {
        if(w->talkPage==4 && w->talkStep==3 && !w->picture_fade_state) {
            w->picture_fade_state=1;platform_event("CAMPAIGN_PICTURE_FADE",1);
        }
        if(w->picture_fade_state==1 && ++w->picture_fade_ticks==50) {
            w->picture_fade_state=5;platform_event("CAMPAIGN_PICTURE_FADE",5);
        }
    }
    if(w->scene==100&&w->talkStep==4)w->talkStep=5;
    else if((pressed&DOTR_CONFIRM) && w->talkStep==4) {w->talkStep=5;SzSound_PlaySE(0,2);
        if(w->scene==10080&&w->talkPage==3)platform_music(26,1);
    }
    bool result=map_result_scene(w->scene);
    bool event=map_event(w->scene)!=NULL;
    if(result&&w->talkStep==2&&w->unk53A0<100) {
        w->unk53A0+=20;
        if(w->unk53A0<100)return;
    }
    int i,j,flagB=w->talkSpeaker<=1,count=dialogue_line_count[dialogue_message_index()];
#include "dialogue_logic.inc"
    if(w->talkStep==12) {
        if(event) {w->phase=DIALOGUE_NEXT;return;}
        if(result) {
            if(w->unk53A0)w->unk53A0-=20;
            else w->phase=DIALOGUE_NEXT;
            return;
        }
        switch(w->scene) {
        case 10040:w->talkStep=13;break;
        case 10041:begin_scene(10050);break;
        case 10050:w->phase=DIALOGUE_PRACTICE;w->choice=0;w->window_open=0;w->window_closing=false;platform_event("CAMPAIGN_PRACTICE_CHOICE",10050);break;
        case 10060:begin_scene(10070);break;
        case 10070:w->phase=DIALOGUE_DECK;w->choice=0;w->window_open=0;w->deck_phase=0;w->deck_done=0;w->deck_sound=0;w->deck_slide[0]=0;w->deck_slide[1]=-100;w->deck_slide[2]=-200;platform_event("CAMPAIGN_DECK_CHOICE",10070);break;
        case 10071:begin_scene(10080);break;
        case 10080:begin_scene(10090);break;
        case 10090:w->phase=DIALOGUE_FACTION;w->choice=(w->completed_factions&1u)?0:1;platform_event("CAMPAIGN_FACTION_CHOICE",10090);break;
        case 11000:w->talkStep=13;break;
        case 12000:if(w->picture_fade_state==5)w->talkStep=13;break;
        case 100:w->phase=DIALOGUE_NEXT;return;
        case 11020:w->talkStep=13;break;
        }
    }
    if(w->talkStep==14) {
        if(w->scene==11020) {w->phase=DIALOGUE_NEXT;return;}
        if(w->scene==10040) {w->phase=DIALOGUE_OPEN_NAME;campaign_scene_dialogue(10040);}
        else {
            assert(w->scene==11000 || w->scene==12000);
            w->talkStep=w->talkPage=0;w->phase=DIALOGUE_DEPART;
            w->picture_fade_state=w->picture_fade_ticks=0;
            platform_event("CAMPAIGN_DEPARTURE",w->scene);
        }
    }
}
