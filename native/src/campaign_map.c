#include "campaign_map.h"
#include "campaign_deck.h"
#include "map_data.h"
#include "practice.h"
#include "dialogue.h"
#include "dotr_pad.h"
#include "dotrdc_math.h"
#include "profile.h"
#include <assert.h>
#include <string.h>
static campaign_map_t map;
static uint32_t generation;
static const unsigned cinema_target[4][3]={{0,0,0},{64,0,0},{64,64,0},{64,64,116}};
const campaign_map_t *campaign_map_state(void) {return &map;}
void campaign_map_reset(void) {
    memset(&map,0,sizeof(map));
    map.panel=map.hover_icon=MAP_NO_ICON;map.hover_place=-1;
    if(++generation==0)++generation;
}
bool campaign_map_owns_cancel(void) {
    return map.active && (map.hud_step||map.hud_open||map.panel!=MAP_NO_ICON||map.save_status!=CAMPAIGN_SAVE_IDLE||
        (map.campaign&&map.flow.phase!=CAMPAIGN_FLOW_ROUTE_READY));
}
uint64_t campaign_map_frame_token(void) {
    return map.active && map.campaign?((uint64_t)generation<<32)|map.frame:0;
}
void campaign_map_frame_submitted(uint64_t token) {
    if(!token || token!=campaign_map_frame_token() || map.cover)return;
    if(map.save_status==CAMPAIGN_SAVE_PENDING)map.save_presented=true;
    campaign_flow_t *f=&map.flow;
    if(!memcmp(map.cinema,cinema_target[f->cinema_mode],sizeof(map.cinema)))
        campaign_flow_cinema_done(f,f->cinema_request);
    if((f->phase==CAMPAIGN_FLOW_ARRIVAL_REVEAL||(f->side&&f->phase==CAMPAIGN_FLOW_ROUTE_REVEAL))&&
       (f->reached&(1u<<f->to))&&map.destination_rise==256)f->destination_visible=true;
    if(!f->side&&f->phase==CAMPAIGN_FLOW_ROUTE_REVEAL) {
        bool ready=true;
        for(unsigned i=0;i<CAMPAIGN_LANCASTER_ROUTES;++i)if(f->open_routes&(1u<<i)) {
            const campaign_branch_t *branch=&f->branches[i];
            if(branch->rise[branch->path.count]!=256||map.place_rise[branch->place]!=256)ready=false;
        }
        if(ready)f->destination_visible=true;
    }
    if(f->phase==CAMPAIGN_FLOW_BREST_TALK&&dialogue_state()->scene==11020&&dialogue_state()->phase==DIALOGUE_NEXT)
        f->story_complete=true;
    if(f->phase==CAMPAIGN_FLOW_BREST_WAIT)f->destination_visible=true;
    if(f->phase==CAMPAIGN_FLOW_EVENT&&map.story_started&&dialogue_state()->scene==f->scene&&dialogue_state()->phase==DIALOGUE_NEXT)
        f->story_complete=true;
    if(f->phase==CAMPAIGN_FLOW_ARRIVAL_TEXT&&dialogue_state()->scene==100&&dialogue_state()->phase==DIALOGUE_NEXT) {
        f->arrival_text_complete=true;
    }
    if((f->phase==CAMPAIGN_FLOW_ROUTE_READY||f->phase==CAMPAIGN_FLOW_RESULT)&&map.window==256)
        map.window_presented=true;
    if(f->phase==CAMPAIGN_FLOW_RESULT&&map.result_started&&dialogue_state()->phase==DIALOGUE_NEXT)
        map.result_presented=true;
    if(f->phase==CAMPAIGN_FLOW_ENCOUNTER_READY)map.encounter_presented=true;
    if(f->phase==CAMPAIGN_FLOW_END_SAVE)map.final_save_prompt=true;
    if(f->phase==CAMPAIGN_FLOW_LEADER_TRAVEL && !map.window && f->leader_step==1024)
        f->window_closed=true;
}
void campaign_map_init(unsigned faction) {
    assert(faction<2);campaign_map_reset();map.active=true;map.faction=faction;
    /* Original scene100 starts over place11 (Stonehenge). */
    map.focus=11;map.x=map_places[11].position[0];map.z=map_places[11].position[2];map.cover=128;
    map.hand_x=320;map.hand_y=190;
    map.campaign=true;assert(campaign_flow_begin(&map.flow,faction));
    map.cinema[0]=64;map.cinema[1]=64;map.cinema[2]=116;
    platform_event("CAMPAIGN_MAP_ROUTE",map.flow.route);
}
void campaign_map_camera_axes(unsigned zoom,float *eye_y,float *fy,float *fz) {
    *eye_y=96+96*(float)(int)zoom/256.0f;
    float height=*eye_y,length=shz_sqrtf(height*height+96*96);
    *fy=-*eye_y/length;*fz=-96/length;
}
bool campaign_map_place_screen(unsigned place,float *x,float *y,float *radius) {
    if(place>=22)return false;
    float eye_y,fy,fz;campaign_map_camera_axes(map.zoom,&eye_y,&fy,&fz);
    const float *p=map_places[place].position;
    float dy=p[1]+8.65f-eye_y,dz=p[2]-map.z-96;
    float depth=fy*dy+fz*dz;
    if(depth<1)return false;
    *x=320+800*(p[0]-map.x)/depth;
    *y=224-752*(-fz*dy+fy*dz)/depth;
    *radius=4000/depth;
    return true;
}
static void aim_at_place(unsigned place) {
    float radius;
    if(campaign_map_place_screen(place,&map.hand_x,&map.hand_y,&radius)) {
        map.hand_x=shz_clampf(map.hand_x,0,608);
        map.hand_y=shz_clampf(map.hand_y,0,416);
    }
}
void campaign_map_restore(unsigned faction,unsigned focus,unsigned zoom) {
    campaign_map_init(faction);
    campaign_flow_t *f=&map.flow;
    f->phase=CAMPAIGN_FLOW_ROUTE_READY;
    campaign_map_restore_progress(0,faction?CAMPAIGN_STONEHENGE:1);
    f->cinema_mode=0;f->cinema_completed=f->cinema_request;
    memset(map.cinema,0,sizeof(map.cinema));
    map.destination_rise=256;map.focus=focus;map.zoom=zoom;
    map.x=map_places[focus].position[0];map.z=map_places[focus].position[2];
    f->camera=(campaign_point_t){map.x,map.z};
    aim_at_place(focus);
}
static float hand_delta(unsigned held,unsigned negative,unsigned positive,int axis) {
    if(held&(negative|positive))return 16.0f*((int)!!(held&positive)-(int)!!(held&negative));
    int value=(int)SzPad_GetAnalogInfo(0,axis)-128;
    if(value>=-24&&value<=24)return 0;
    return (float)(value+(value<0?24:-24))*(16.0f/104);
}
static void hand_input(unsigned pressed,unsigned held) {
    float dx=hand_delta(held,DOTR_LEFT,DOTR_RIGHT,2),dy=hand_delta(held,DOTR_UP,DOTR_DOWN,3);
    float raw_x=map.hand_x+dx,raw_y=map.hand_y+dy;
    if((map.hand_x<=0&&dx<0)||(map.hand_x>=608&&dx>0))
        map.x=shz_clampf(map.x+dx*.25f,-240,240);
    if((map.hand_y<=0&&dy<0)||(map.hand_y>=416&&dy>0))
        map.z=shz_clampf(map.z+dy*.25f,-160,320);
    map.hand_x=shz_clampf(raw_x,0,608);map.hand_y=shz_clampf(raw_y,0,416);
    if((pressed&DOTR_PAGE_PREV) && map.zoom>=32)map.zoom-=32;
    if((pressed&DOTR_PAGE_NEXT) && map.zoom<256)map.zoom+=32;
}
void campaign_map_cursor_position(float *x,float *y) {
    const int16_t *icon=map_hud_positions[map.hud_pick];
    float t=(float)(int)map.hud_step/8.0f;
    *x=map.hand_x+(icon[0]+16-map.hand_x)*t;
    *y=map.hand_y+(icon[1]+16-map.hand_y)*t;
}
static void update_hover(void) {
    int old=map.hover_place;map.hover_place=-1;map.hover_icon=MAP_NO_ICON;
    if(map.hud_step) {
        if(map.hud_step==8)map.hover_icon=map.hud_pick;
    } else {
        for(unsigned i=0;i<4;++i) {
            const int16_t *icon=map_hud_positions[i];
            if(map.hand_x>=icon[0]-2&&map.hand_x<=icon[0]+34&&
               map.hand_y>=icon[1]-2&&map.hand_y<=icon[1]+34)map.hover_icon=i;
        }
        if(map.hover_icon==MAP_NO_ICON) {
            float nearest=1.0f;
            unsigned candidates=map.flow.selectable;
            for(unsigned i=0;i<22&&candidates;++i)if(candidates&(1u<<i)) {
                candidates&=~(1u<<i);
                float x,y,radius;
                if(!campaign_map_place_screen(i,&x,&y,&radius))continue;
                float dx=map.hand_x-x,dy=map.hand_y-y;
                float distance=(dx*dx+dy*dy)/(radius*radius);
                if(distance<nearest) {map.hover_place=(int)i;nearest=distance;}
            }
        }
    }
    if(map.hover_place>=0)map.focus=(unsigned)map.hover_place;
    if(old!=map.hover_place)map.window_presented=false;
}
static void activate_icon(campaign_map_icon_t icon) {
    SzSound_PlaySE(0,4);
    if(icon==MAP_SAVE) {
        map.save_status=CAMPAIGN_SAVE_CONFIRM;map.save_presented=false;
        return;
    }
    map.panel=icon;map.panel_step=0;map.panel_closing=false;map.panel_pick=0;
    if(icon==MAP_DECK)campaign_deck_open();
    if(icon==MAP_OPTIONS) {
        map.option_bits=0;
        for(unsigned i=0;i<3;++i)if(SzData_GetOption(0,i))map.option_bits|=1u<<i;
    }
}
static void panel_act(unsigned pressed) {
    if(map.panel_closing) {
        if(--map.panel_step==0)map.panel=MAP_NO_ICON;
        return;
    }
    if(map.panel_step<8) {++map.panel_step;return;}
    unsigned repeat=pressed|(unsigned)SzPad_Check(0,2,DOTR_UP|DOTR_DOWN);
    if(map.panel==MAP_DECK) {
        if(campaign_deck_act(pressed,repeat)) {
            map.panel_closing=true;SzSound_PlaySE(0,5);
        }
        return;
    }
    if(pressed&(DOTR_CANCEL|DOTR_START)) {
        map.panel_closing=true;SzSound_PlaySE(0,5);return;
    }
    unsigned count=map.panel==MAP_HELP?PRACTICE_LESSONS:2;
    if(repeat&(DOTR_UP|DOTR_DOWN)) {
        map.panel_pick=(map.panel_pick+((repeat&DOTR_UP)?count-1:1))%count;
        SzSound_PlaySE(0,3);return;
    }
    if(map.panel==MAP_OPTIONS&&(pressed&(DOTR_LEFT|DOTR_RIGHT))) {
        unsigned old=map.option_bits,bit=2u<<map.panel_pick;
        if(pressed&DOTR_LEFT)map.option_bits|=bit;else map.option_bits&=~bit;
        if(old!=map.option_bits)SzSound_PlaySE(0,3);
        return;
    }
    if(!(pressed&DOTR_CONFIRM))return;
    if(map.panel==MAP_HELP) {
        if(practice_request_help(map.panel_pick)) {
            map.panel=MAP_NO_ICON;map.panel_step=0;
            SzSound_PlaySE(0,1);
        }
    } else if(map.panel==MAP_OPTIONS) {
        for(unsigned s=0;s<2;++s)for(unsigned i=0;i<3;++i)
            SzData_SetOption(s,i,(map.option_bits>>i)&1);
        map.panel_closing=true;SzSound_PlaySE(0,4);
    }
}
static bool map_hud_input(unsigned pressed) {
    if(pressed&DOTR_START) {
        map.hud_open=!map.hud_open;
        if(map.hud_open&&!map.hud_step)map.hud_pick=MAP_DECK;
        SzSound_PlaySE(0,map.hud_open?4:5);
    } else if((pressed&DOTR_CANCEL)&&map.hud_open) {
        map.hud_open=false;SzSound_PlaySE(0,5);
    }
    if(map.hud_open) {
        unsigned next=map.hud_pick;
        if(pressed&DOTR_LEFT)next&=~1u;
        if(pressed&DOTR_RIGHT)next|=1;
        if(pressed&DOTR_UP)next&=~2u;
        if(pressed&DOTR_DOWN)next|=2;
        if(next!=(unsigned)map.hud_pick) {map.hud_pick=next;SzSound_PlaySE(0,3);}
        if(map.hud_step<8)++map.hud_step;
        else if(pressed&DOTR_CONFIRM)activate_icon(map.hud_pick);
        return true;
    }
    if(!map.hud_step)return false;
    --map.hud_step;
    return true;
}
static void campaign_act(unsigned pressed,unsigned held) {
    campaign_flow_t *f=&map.flow;
    if((pressed&DOTR_CANCEL) && (f->phase==CAMPAIGN_FLOW_LEADER_TRAVEL||f->phase==CAMPAIGN_FLOW_ENCOUNTER_READY)) {
        assert(campaign_flow_cancel_selection(f));map.window=0;map.window_presented=false;
        map.encounter_presented=map.duel_unavailable=false;
        map.x=f->camera.x;map.z=f->camera.z;
        aim_at_place(f->to);update_hover();
        platform_event("CAMPAIGN_SELECTION_CANCEL",f->to);return;
    }
    campaign_flow_phase_t before=f->phase;bool reached=(f->reached&(1u<<f->to))!=0;
    unsigned previous_scene=f->scene;
    if(before==CAMPAIGN_FLOW_ROUTE_READY) {
        bool hud_input=map_hud_input(pressed);
        if(!hud_input)hand_input(pressed,held);
        f->camera=(campaign_point_t){map.x,map.z};
        update_hover();
        if(!hud_input&&(pressed&DOTR_CONFIRM)&&map.hover_icon!=MAP_NO_ICON)activate_icon(map.hover_icon);
        else if(!hud_input&&(pressed&DOTR_CONFIRM)&&map.window_presented&&map.hover_place>=0) {
            assert(campaign_flow_select(f,map.focus));map.window_presented=false;
            platform_event("CAMPAIGN_DESTINATION_SELECT",f->to);
        } else if(map.hover_place>=0&&!hud_input) {
            if(map.window<256)map.window=map.window<236?map.window+20:256;
        } else if(map.window) {
            map.window=map.window>20?map.window-20:0;map.window_presented=false;
        }
    }
    if(f->phase==CAMPAIGN_FLOW_LEADER_TRAVEL) {
        map.window=map.window>20?map.window-20:0;
    }
    if(before==CAMPAIGN_FLOW_RESULT) {
        if(!map.result_presented&&map.window<256)map.window=map.window<236?map.window+20:256;
        if(map.window_presented&&!map.result_started) {
            dialogue_begin_map_result(f->scene,f->side);
            map.result_started=true;
        }
        if(map.result_presented) {
            if(map.window) {
                map.window=map.window>26?map.window-26:0;
                return;
            }
            const unsigned rose_places=CAMPAIGN_LANCASTER_REGULAR&~(1u<<3);
            bool award_rose=f->side?f->to!=CAMPAIGN_YORK_MAKO:
                (rose_places&(1u<<f->to))||f->scene==312;
            if(map.result_won&&award_rose&&map.result_rose_ticks<128) {
                ++map.result_rose_ticks;return;
            }
            if(map.result_won) {
                if(f->side) {
                    campaign_flow_york_win(f);
                } else campaign_flow_lancaster_win(f);
                platform_event("CAMPAIGN_ROUTE_UNLOCK",f->to);
            } else {
                f->phase=CAMPAIGN_FLOW_ROUTE_READY;
                f->scene=0;
            }
            map.window=0;map.window_presented=false;
        }
    }
    if(before==CAMPAIGN_FLOW_EVENT) {
        if(map.story_ticks<1024)++map.story_ticks;
        unsigned delay=f->scene==11122?92:f->scene==11142?86:
            f->scene==11144||f->scene==11146||f->scene==11182?96:0;
        if(map.story_ticks>delay&&!map.story_started&&f->cinema_completed==f->cinema_request) {
            map.story_started=true;
            dialogue_begin_map_event(f->scene);
        }
        if(f->scene==CAMPAIGN_RICHARD_AFTERMATH&&map.story_started) {
            const dialogue_state_t *w=dialogue_state();
            if(w->talkPage>=4&&map.story_cue==0) {platform_music(29,0);map.story_cue=1;}
            if(w->talkPage>=6&&map.story_cue==1) {platform_music(29,1);map.story_cue=2;}
        }
        if(f->scene==CAMPAIGN_SETO_AFTERMATH&&map.story_started) {
            const dialogue_state_t *w=dialogue_state();
            if(w->talkPage>=3&&map.story_cue==0) {platform_music(31,1);map.story_cue=1;}
            if(w->talkPage>=13&&map.story_cue==1) {platform_music(32,1);map.story_cue=2;}
        }
        if(f->story_complete)assert(campaign_flow_event_advance(f));
    }
    if(before==CAMPAIGN_FLOW_END_SAVE) {
        if(map.final_save_prompt&&(pressed&DOTR_CANCEL||
           (pressed&DOTR_CONFIRM&&map.final_save_accepted&&map.save_status==CAMPAIGN_SAVE_OK))) {
            f->phase=CAMPAIGN_FLOW_END_MOVIE;
            platform_event("CAMPAIGN_ENDING_MOVIE",2);
        } else if(map.final_save_prompt&&(pressed&DOTR_CONFIRM)) {
            map.final_save_accepted=true;
            map.save_status=CAMPAIGN_SAVE_PENDING;map.save_presented=false;
        }
        return;
    }
    if(before==CAMPAIGN_FLOW_END_MOVIE) {
        if(map.movie_done||(pressed&(DOTR_START|DOTR_CANCEL))) {
            f->phase=CAMPAIGN_FLOW_COMPLETE;
            platform_event("CAMPAIGN_LANCASTER_COMPLETE",f->defeated);
        }
        return;
    }
    if(f->cinema_completed!=f->cinema_request) {
        const unsigned *desired=cinema_target[f->cinema_mode];
        bool extending=false;
        for(unsigned i=0;i<3;++i) {
            unsigned cap=desired[i];
            if(map.cinema[i]<cap) {
                if(extending)continue;
                map.cinema[i]=cap-map.cinema[i]<8?cap:map.cinema[i]+8;
                extending=true;
            }
            if(map.cinema[i]>cap)map.cinema[i]=map.cinema[i]-cap<8?cap:map.cinema[i]-8;
        }
    }
    if(before==CAMPAIGN_FLOW_BREST_WAIT&&(pressed&DOTR_CONFIRM)&&campaign_flow_confirm_brest(f))
        SzSound_PlaySE(0,2);
    if(before==CAMPAIGN_FLOW_BREST_TALK&&f->cinema_completed==f->cinema_request&&dialogue_state()->scene!=11020)
        dialogue_begin_map_story(11020);
    campaign_flow_tick(f);
    if(reached && (f->reached&(1u<<f->to)) && map.destination_rise<256)map.destination_rise+=4;
    if(!f->side)for(unsigned i=2;i<=CAMPAIGN_STONEHENGE;++i)
        if((f->reached&(1u<<i))&&map.place_rise[i]<256)map.place_rise[i]+=4;
    map.x=f->camera.x;map.z=f->camera.z;
    if(f->phase==CAMPAIGN_FLOW_ENCOUNTER_READY&&before==CAMPAIGN_FLOW_LEADER_TRAVEL) {
        unsigned stage=campaign_duelist_stage(f->side,f->to,f->defeated);
        unsigned challenge=f->side&&f->to==CAMPAIGN_YORK_DOCK?CAMPAIGN_YORK_BOARDING:
            stage==10&&!(f->defeated&(1u<<CAMPAIGN_BOSWORTH))?CAMPAIGN_RICHARD_CHALLENGE:
            stage==1?CAMPAIGN_SETO_CHALLENGE:
            stage==20&&!(f->defeated&CAMPAIGN_LANCASTER_CLEARED)?CAMPAIGN_MANAWYDDAN_CHALLENGE:0;
        if(!challenge&&stage&&!(f->defeated&campaign_victory_bit(f->side,f->to,stage)))
            challenge=CAMPAIGN_OPPONENT_CHALLENGE_BASE+f->to;
        if(challenge)campaign_flow_event_begin(f,challenge);
    }
    if(f->phase==CAMPAIGN_FLOW_EVENT&&(before!=f->phase||previous_scene!=f->scene)) {
        map.story_ticks=map.story_cue=0;map.story_started=false;
        switch(f->scene) {
        case CAMPAIGN_YORK_BOARDING:platform_music(35,1);break;
        case CAMPAIGN_YORK_LETTER:platform_music(28,0);break;
        case CAMPAIGN_YORK_LETTER_PICTURE:platform_music(28,1);break;
        case CAMPAIGN_SETO_AFTERMATH:platform_music(31,0);break;
        case CAMPAIGN_MANAWYDDAN_ARRIVAL:platform_music(33,1);break;
        case CAMPAIGN_EPILOGUE_PICTURE:platform_music(34,1);break;
        default:break;
        }
        if(f->scene==CAMPAIGN_BOSWORTH_REVEAL)f->camera=(campaign_point_t){map_places[7].position[0],map_places[7].position[2]};
        if(f->scene==CAMPAIGN_MANAWYDDAN_ARRIVAL||f->scene==CAMPAIGN_EPILOGUE)
            f->camera=(campaign_point_t){map_places[11].position[0],map_places[11].position[2]};
    }
    if(f->phase!=before) {
        platform_event("CAMPAIGN_MAP_PHASE",f->phase);
        if(f->phase==CAMPAIGN_FLOW_ARRIVAL_TEXT)dialogue_begin_map_story(100);
        if(f->phase==CAMPAIGN_FLOW_ARRIVAL_REVEAL&&f->scene==100)platform_music(27,0);
        if(f->phase==CAMPAIGN_FLOW_BREST_PAN)platform_music(27,1);
        if(f->phase==CAMPAIGN_FLOW_BREST_EXIT)platform_music(4,0);
        if(f->phase==CAMPAIGN_FLOW_SHIP_PREPARE) {
            map.destination_rise=0;
            if(!f->side||f->route==5)platform_music(f->side?35:4,1);
        }
        if(f->side&&f->phase==CAMPAIGN_FLOW_ROUTE_REVEAL)map.destination_rise=0;
        if(f->phase==CAMPAIGN_FLOW_ROUTE_READY) {
            if(before==CAMPAIGN_FLOW_EVENT||(f->side&&before==CAMPAIGN_FLOW_ARRIVAL_REVEAL))platform_music(4,1);
            if(f->side||before==CAMPAIGN_FLOW_RESULT)map.focus=f->to;
            else if(f->reveal_places)for(unsigned i=2;i<=CAMPAIGN_STONEHENGE;++i)if(f->reveal_places&(1u<<i)) {
                map.focus=i;break;
            }
            aim_at_place(map.focus);update_hover();
        }
        if(f->phase==CAMPAIGN_FLOW_ENCOUNTER_READY) {
            campaign_encounter_t encounter;assert(campaign_flow_encounter(f,&encounter));
            platform_event("CAMPAIGN_ENCOUNTER_ARENA",encounter.arena);
            platform_event("CAMPAIGN_ENCOUNTER_MENU3",encounter.menu3_deck);
            platform_event("CAMPAIGN_ENCOUNTER_MENU4",encounter.menu4_deck);
        }
    }
}
void campaign_map_launch_encounter(void) {
    if(!map.encounter_presented||map.duel_unavailable)return;
    campaign_encounter_t encounter;
    if(campaign_flow_encounter(&map.flow,&encounter)&&campaign_duel_available(&encounter)) {
        if(!practice_request_campaign(&encounter))map.duel_unavailable=true;
        map.encounter_presented=false;
    }
}
void campaign_map_duel_return(bool won) {
    if(map.flow.phase!=CAMPAIGN_FLOW_ENCOUNTER_READY)return;
    unsigned *record=won?&map.wins:&map.losses;
    if(*record<9999)++*record;
    campaign_flow_t *f=&map.flow;
    unsigned arena=f->to;
    f->leader_place=arena;f->leader=f->camera;
    unsigned stage=campaign_duelist_stage(f->side,arena,f->defeated);
    unsigned victory_bit=campaign_victory_bit(f->side,arena,stage);
    if(!(f->defeated&victory_bit)) {
        f->phase=CAMPAIGN_FLOW_RESULT;
        f->scene=stage==20?(won?313:213):(won?301:201)+arena-(f->side?CAMPAIGN_YORK_FIRST:0);
        map.result_won=won;map.result_started=map.result_presented=false;map.result_rose_ticks=0;
    } else {
        f->phase=CAMPAIGN_FLOW_ROUTE_READY;
        f->scene=0;
    }
    map.window=0;map.window_presented=false;
    map.encounter_presented=map.duel_unavailable=false;
    map.focus=arena;map.hover_place=-1;
    map.x=map.flow.camera.x;map.z=map.flow.camera.z;
    aim_at_place(map.flow.to);update_hover();
}
void campaign_map_movie_done(void) {
    if(map.flow.phase==CAMPAIGN_FLOW_END_MOVIE)map.movie_done=true;
}
void campaign_map_restore_progress(unsigned defeated,unsigned leader_place) {
    campaign_flow_t *f=&map.flow;
    if(leader_place>=22)return;
    if(map.faction)campaign_flow_restore_york(f,defeated,map.focus);
    else {
        if(!campaign_lancaster_progress_valid(defeated))return;
        campaign_flow_restore_lancaster(f,defeated);
        f->from=f->to=leader_place;
    }
    f->leader_place=leader_place;
    f->leader=(campaign_point_t){map_places[leader_place].position[0],map_places[leader_place].position[2]};
    for(unsigned i=2;i<=CAMPAIGN_STONEHENGE;++i)
        if(f->reached&(1u<<i))map.place_rise[i]=256;
}
void campaign_map_restore_record(unsigned wins,unsigned losses) {
    map.wins=wins;map.losses=losses;
}
void campaign_map_act(unsigned pressed,unsigned held) {
    if(!map.active)return;
    ++map.frame;
    if(map.cover) {
        map.cover-=8;if(!map.cover)platform_music(4,1);
        return;
    }
    if(map.save_status==CAMPAIGN_SAVE_PENDING) {
        if(map.save_presented)map.save_status=campaign_save_write();
        return;
    }
    if(map.save_status!=CAMPAIGN_SAVE_IDLE&&map.flow.phase==CAMPAIGN_FLOW_ROUTE_READY) {
        if(pressed&DOTR_CANCEL)map.save_status=CAMPAIGN_SAVE_IDLE;
        else if(pressed&DOTR_CONFIRM) {
            map.save_status=map.save_status==CAMPAIGN_SAVE_CONFIRM?CAMPAIGN_SAVE_PENDING:CAMPAIGN_SAVE_IDLE;
            map.save_presented=false;
        }
        return;
    }
    if(map.panel!=MAP_NO_ICON) {panel_act(pressed);return;}
    if(map.campaign) {campaign_act(pressed,held);return;}
}
