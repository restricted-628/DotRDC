/* Native campaign movement core. Rendering and duel-engine admission are
 * separate consumers; this module neither mutates profiles nor pushes modes. */
#include "campaign_flow.h"
#include "route_data.h"
#include "map_data.h"
#include "dotrdc_math.h"
#include <string.h>

static const route_source_t *route_source(unsigned side,unsigned route) {
    if(side>=2 || route>=16 || !route_sources[side][route].count)return NULL;
    return &route_sources[side][route];
}
bool campaign_route_endpoints(unsigned side,unsigned route,unsigned *from,unsigned *to) {
    const route_source_t *r=route_source(side,route);
    if(!r || !from || !to)return false;
    *from=r->start;*to=r->end;return true;
}
/* Unit knot intervals are verified by Taku_spline_init. Solve the natural
 * cubic once for this route, using float throughout on SH-4. At most 16
 * control points and 64 output samples; empty retail rows are not curves. */
bool campaign_path_build(unsigned side,unsigned route,campaign_path_t *out) {
    if(!out)return false;
    memset(out,0,sizeof(*out));
    const route_source_t *r=route_source(side,route);if(!r)return false;
    unsigned n=r->count;
    float slope[2][16],gamma[16],rhs[16];
    for(unsigned axis=0;axis<2;++axis) {
        rhs[0]=3.0f*(r->points[2+axis]-r->points[axis]);
        rhs[n-1]=3.0f*(r->points[(n-1)*2+axis]-r->points[(n-2)*2+axis]);
        for(unsigned i=1;i+1<n;++i)
            rhs[i]=3.0f*((r->points[i*2+axis]-r->points[(i-1)*2+axis])+(r->points[(i+1)*2+axis]-r->points[i*2+axis]));
        float divisor=2.0f;slope[axis][0]=rhs[0]/divisor;
        for(unsigned i=1;i<n;++i) {
            gamma[i]=1.0f/divisor;divisor=(i==n-1?2.0f:4.0f)-gamma[i];
            slope[axis][i]=(rhs[i]-slope[axis][i-1])/divisor;
        }
        for(unsigned i=n-1;i-->0;)slope[axis][i]-=gamma[i+1]*slope[axis][i+1];
    }
    unsigned written=0;
    for(unsigned segment=0;segment+1<n;++segment) {
        float c[2],q[2],l[2],p[2];
        for(unsigned axis=0;axis<2;++axis) {
            p[axis]=r->points[segment*2+axis];float next=r->points[(segment+1)*2+axis];
            c[axis]=slope[axis][segment]+slope[axis][segment+1]+2.0f*(p[axis]-next);
            q[axis]=3.0f*(next-p[axis])-(2.0f*slope[axis][segment]+slope[axis][segment+1]);
            l[axis]=slope[axis][segment];
        }
        float dx=r->points[(segment+1)*2]-p[0],dz=r->points[(segment+1)*2+1]-p[1];
        float distance2=dx*dx+dz*dz;
        unsigned samples=(unsigned)(int)(shz_sqrtf(distance2)/4.0f);
        /* FSRRA supplies an approximate seed. Correct the integer threshold
         * against the squared distance so an exact four-unit boundary cannot
         * lose a route sample through reciprocal-square-root rounding. */
        while(samples && (4.0f*samples)*(4.0f*samples)>distance2)--samples;
        while((4.0f*(samples+1))*(4.0f*(samples+1))<=distance2)++samples;
        if(!r->mode && !samples)goto invalid;
        float t=0.0f;unsigned i=0;
        for(;;) {
            if(r->mode) {if(t>(segment+2<n?1.0f-0.1f:1.0f))break;}
            else {if(i>samples || (i==samples && segment+2<n))break;t=(float)(int)i/(float)(int)samples;}
            if(written==CAMPAIGN_PATH_CAPACITY)goto invalid;
            out->point[written++]=(campaign_point_t){p[0]+t*(l[0]+t*(q[0]+c[0]*t)),p[1]+t*(l[1]+t*(q[1]+c[1]*t))};
            if(r->mode)t+=0.1f;else ++i;
        }
    }
    if(written<2)goto invalid;
    out->count=written-1;return true;
invalid:
    memset(out,0,sizeof(*out));return false;
}
void campaign_motion_begin(campaign_motion_t *m,const campaign_path_t *p) {
    memset(m,0,sizeof(*m));m->position=p->point[0];
}
void campaign_motion_tick(campaign_motion_t *m,const campaign_path_t *p) {
    if(m->point>=p->count) {m->position=p->point[p->count];m->done=true;return;}
    campaign_point_t a=p->point[m->point],b=p->point[m->point+1];
    /* Match draw-before-advance: the endpoint is published on the tick after
     * the last segment rolls over. Never read point[count+1] or point[-1]. */
    float t=(float)(int)m->fraction/1024.0f;
    m->position=(campaign_point_t){a.x+(b.x-a.x)*t,a.z+(b.z-a.z)*t};
    m->fraction+=256;
    if(m->fraction>=1024) {m->fraction=0;++m->point;}
}
static campaign_point_t place(unsigned i) {
    return (campaign_point_t){map_places[i].position[0],map_places[i].position[2]};
}
static campaign_point_t blend(campaign_point_t a,campaign_point_t b,unsigned step) {
    float t=(float)(int)step/256.0f;
    return (campaign_point_t){a.x*(1.0f-t)+b.x*t,a.z*(1.0f-t)+b.z*t};
}
static void cinema(campaign_flow_t *f,unsigned mode) {
    f->cinema_mode=mode;++f->cinema_request;
}
/* Taku_Camp_Window sets SelectedBattleArena to the opponent name ID minus 196.
 * Taku_Camp_Set_Go_Duel uses that selector for both the field and CPU menu ID. */
static const char *const duelist_names[]={
    [1]="Seto", [2]="Weevil Underwood", [3]="Rex Raptor", [4]="Keith",
    [5]="Ishtar", [6]="Necromancer", [7]="Darkness-ruler", [8]="Labyrinth-ruler",
    [9]="Pegasus Crawford", [10]="Richard Slysheen of York",
    [11]="Tea", [12]="T. Tristan Grey", [13]="Margaret Mai Beaufort",
    [14]="Mako", [15]="Joey", [20]="Manawyddan fab Llyr"
};
const char *campaign_duelist_name(unsigned stage) {
    return stage<sizeof(duelist_names)/sizeof(*duelist_names)?duelist_names[stage]:NULL;
}
unsigned campaign_duelist_stage(unsigned side,unsigned arena,uint32_t defeated) {
    static const uint8_t stages[]={0,0,2,9,8,4,7,10,3,6,5,1};
    if(side) {
        static const uint8_t york[]={11,12,13,0,14,0,15};
        unsigned index=arena-CAMPAIGN_YORK_FIRST;
        return index<sizeof(york)?york[index]:0;
    }
    if(arena==CAMPAIGN_STONEHENGE&&(defeated&CAMPAIGN_SETO_WON))return 20;
    return arena<sizeof(stages)?stages[arena]:0;
}
unsigned campaign_victory_bit(unsigned side,unsigned arena,unsigned stage) {
    if(!stage)return 0;
    /* York uses consecutive bits by duelist. The ports in its place
     * table have no battle, and retain the original first three save bits. */
    if(side)return 1u<<(stage-11);
    return stage==20?CAMPAIGN_LANCASTER_CLEARED:1u<<arena;
}
static unsigned other_end(unsigned place,const route_source_t *r) {
    return r->start==place?r->end:r->start;
}
uint32_t campaign_lancaster_places(uint32_t defeated) {
    uint32_t places=(1u<<2)|(1u<<8);
    for(unsigned i=2;i<=10;++i)if(defeated&(1u<<i))
        for(unsigned k=0;k<10;++k)
            if(lancaster_place_routes[i]&(1u<<k))places|=1u<<other_end(i,&route_sources[0][k+1]);
    if((defeated&CAMPAIGN_LANCASTER_REGULAR)==CAMPAIGN_LANCASTER_REGULAR)places|=1u<<CAMPAIGN_BOSWORTH;
    if(defeated&(1u<<CAMPAIGN_BOSWORTH))places|=CAMPAIGN_SETO_WON;
    return places;
}
bool campaign_lancaster_progress_valid(uint32_t defeated) {
    if(defeated&~CAMPAIGN_LANCASTER_PROGRESS)return false;
    if((defeated&CAMPAIGN_LANCASTER_CLEARED)&&!(defeated&CAMPAIGN_SETO_WON))return false;
    defeated&=CAMPAIGN_LANCASTER_DUELS;
    unsigned connected=0,previous;
    do {
        previous=connected;
        connected|=defeated&campaign_lancaster_places(connected);
    } while(previous!=connected);
    return connected==defeated;
}
static bool open_lancaster_route(campaign_flow_t *f,unsigned route,unsigned from) {
    unsigned bit=1u<<(route-1);
    if(f->open_routes&bit)return true;
    campaign_branch_t *branch=&f->branches[route-1];
    const route_source_t *r=&route_sources[0][route];
    if(!campaign_path_build(0,route,&branch->path))return false;
    branch->place=other_end(from,r);
    if(r->start!=from)for(unsigned a=0,b=branch->path.count;a<b;++a,--b) {
        campaign_point_t point=branch->path.point[a];
        branch->path.point[a]=branch->path.point[b];branch->path.point[b]=point;
    }
    f->reveal_places|=1u<<branch->place;f->open_routes|=bit;
    return true;
}
static bool open_lancaster_routes(campaign_flow_t *f,unsigned from) {
    uint32_t routes=lancaster_place_routes[from];
    for(unsigned k=0;k<10;++k)if((routes&(1u<<k))&&!open_lancaster_route(f,k+1,from))return false;
    return true;
}
static bool open_bosworth(campaign_flow_t *f) {
    for(unsigned route=11;route<=13;++route)
        if(!open_lancaster_route(f,route,route_sources[0][route].start))return false;
    return true;
}
void campaign_flow_restore_lancaster(campaign_flow_t *f,uint32_t defeated) {
    f->defeated=defeated;
    bool ready=open_lancaster_routes(f,1);
    for(unsigned i=2;i<=10;++i)if((defeated&CAMPAIGN_LANCASTER_REGULAR)&(1u<<i))
        ready=open_lancaster_routes(f,i)&&ready;
    if((defeated&CAMPAIGN_LANCASTER_REGULAR)==CAMPAIGN_LANCASTER_REGULAR)ready=open_bosworth(f)&&ready;
    if(defeated&(1u<<CAMPAIGN_BOSWORTH))ready=open_lancaster_route(f,14,CAMPAIGN_BOSWORTH)&&ready;
    for(unsigned k=0;k<CAMPAIGN_LANCASTER_ROUTES;++k)if(f->open_routes&(1u<<k)) {
        campaign_branch_t *branch=&f->branches[k];
        branch->point=branch->path.count;
        for(unsigned i=0;i<=branch->point;++i)branch->rise[i]=256;
    }
    f->selectable=campaign_lancaster_places(defeated);
    f->reached=f->selectable|3u;f->reveal_places=0;
    f->scene=102;f->phase=ready?CAMPAIGN_FLOW_ROUTE_READY:CAMPAIGN_FLOW_OFF;
}
static void ready_for_reveal(campaign_flow_t *f,unsigned scene) {
    f->reveal_places&=~f->reached;
    f->scene=scene;
    f->phase=CAMPAIGN_FLOW_ROUTE_REVEAL;
    f->destination_visible=false;
    f->focus_phase=f->focus_step=0;f->camera_from=f->camera;
    cinema(f,0);
}
void campaign_flow_lancaster_win(campaign_flow_t *f) {
    unsigned stage=campaign_duelist_stage(0,f->to,f->defeated);
    f->leader_place=f->to;f->leader=place(f->to);
    f->reveal_places=0;
    f->defeated|=campaign_victory_bit(0,f->to,stage);
    if(stage==20)campaign_flow_event_begin(f,CAMPAIGN_MANAWYDDAN_AFTERMATH);
    else if(stage==1)campaign_flow_event_begin(f,CAMPAIGN_SETO_AFTERMATH);
    else if(stage==10)campaign_flow_event_begin(f,CAMPAIGN_RICHARD_AFTERMATH);
    else if(!open_lancaster_routes(f,f->to))f->phase=CAMPAIGN_FLOW_OFF;
    else if((f->defeated&CAMPAIGN_LANCASTER_REGULAR)==CAMPAIGN_LANCASTER_REGULAR)
        campaign_flow_event_begin(f,CAMPAIGN_YORK_LETTER);
    else ready_for_reveal(f,101+f->to);
}
unsigned campaign_york_destination(uint32_t defeated) {
    if(defeated&8u)return CAMPAIGN_YORK_JOEY;
    return CAMPAIGN_YORK_FIRST+!!(defeated&1u)+!!(defeated&2u)+!!(defeated&4u);
}
static bool york_route(campaign_flow_t *f,unsigned route) {
    f->route=route;
    return campaign_path_build(1,route,&f->path)&&campaign_route_endpoints(1,route,&f->from,&f->to);
}
void campaign_flow_restore_york(campaign_flow_t *f,uint32_t defeated,unsigned focus) {
    unsigned destination=campaign_york_destination(defeated);
    if(defeated==CAMPAIGN_YORK_BRITAIN_WON&&focus==CAMPAIGN_YORK_MAKO)destination=focus;
    unsigned route=destination-CAMPAIGN_YORK_FIRST;
    f->defeated=defeated;
    f->reached=1u<<destination;f->open_routes=0;
    for(unsigned k=0;k<route;++k) {
        f->reached|=1u<<route_sources[1][k].end;
        if(k==4||k==5)continue;
        if(!campaign_path_build(1,k,&f->branches[k].path)) {f->phase=CAMPAIGN_FLOW_OFF;return;}
        f->open_routes|=1u<<k;
    }
    if(!york_route(f,route)) {f->phase=CAMPAIGN_FLOW_OFF;return;}
    f->selectable=1u<<f->to;
    f->destination_visible=true;
    f->scene=0;f->phase=CAMPAIGN_FLOW_ROUTE_READY;
}
static bool voyage(campaign_flow_t *f,unsigned scene,unsigned route);
static void york_land_reveal(campaign_flow_t *f,unsigned route) {
    if(!york_route(f,route)) {f->phase=CAMPAIGN_FLOW_OFF;return;}
    f->reveal_point=0;
    memset(f->rise,0,sizeof(f->rise));
    ready_for_reveal(f,100+f->route);
}
void campaign_flow_york_win(campaign_flow_t *f) {
    unsigned arena=f->to;
    f->defeated|=campaign_victory_bit(1,arena,campaign_duelist_stage(1,arena,f->defeated));
    if(arena==CAMPAIGN_YORK_JOEY) {
        f->phase=CAMPAIGN_FLOW_ROUTE_READY;f->scene=0;return;
    }
    if(arena==CAMPAIGN_YORK_MAKO) {
        if(!voyage(f,CAMPAIGN_YORK_LANDING,5))f->phase=CAMPAIGN_FLOW_OFF;
        return;
    }
    f->branches[f->route].path=f->path;
    f->open_routes|=1u<<f->route;
    york_land_reveal(f,f->route+1);
}
void campaign_flow_event_begin(campaign_flow_t *f,unsigned scene) {
    f->scene=scene;f->story_complete=false;f->phase=CAMPAIGN_FLOW_EVENT;
    f->picture_pan=0;
    cinema(f,scene==CAMPAIGN_YORK_BOARDING||scene==CAMPAIGN_YORK_AT_SEA||scene==CAMPAIGN_YORK_LANDING?2:0);
}
bool campaign_flow_event_advance(campaign_flow_t *f) {
    if(!f->story_complete)return false;
    if(f->scene==CAMPAIGN_OPPONENT_CHALLENGE_BASE+f->to) {
        f->phase=CAMPAIGN_FLOW_ENCOUNTER_READY;return true;
    }
    static const uint16_t chains[][2]={
        {11120,11122},{11122,11124},
        {11140,11142},{11142,11143},{11143,11144},{11144,11146},{11146,11147},{11147,11148},{11148,11149},
        {11160,11162},{11180,11182},{11182,11184}
    };
    for(unsigned i=0;i<sizeof(chains)/sizeof(*chains);++i)if(f->scene==chains[i][0]) {
        campaign_flow_event_begin(f,chains[i][1]);return true;
    }
    switch(f->scene) {
    case CAMPAIGN_YORK_BOARDING:
        f->branches[3].path=f->path;
        f->open_routes|=1u<<3;
        return voyage(f,104,4);
    case CAMPAIGN_YORK_AT_SEA:
    case CAMPAIGN_YORK_LANDING:
        f->reached|=1u<<f->to;
        f->phase=CAMPAIGN_FLOW_ARRIVAL_REVEAL;
        return true;
    case CAMPAIGN_BOSWORTH_REVEAL:
        if(!open_bosworth(f))return false;
        ready_for_reveal(f,108);return true;
    case CAMPAIGN_STONEHENGE_REVEAL:
        if(!open_lancaster_route(f,14,CAMPAIGN_BOSWORTH))return false;
        ready_for_reveal(f,112);return true;
    case CAMPAIGN_MANAWYDDAN_ARRIVAL:
        f->phase=CAMPAIGN_FLOW_ROUTE_READY;f->scene=0;return true;
    case CAMPAIGN_EPILOGUE:
        f->phase=CAMPAIGN_FLOW_END_SAVE;return true;
    case CAMPAIGN_RICHARD_CHALLENGE:
    case CAMPAIGN_SETO_CHALLENGE:
    case CAMPAIGN_MANAWYDDAN_CHALLENGE:
        f->phase=CAMPAIGN_FLOW_ENCOUNTER_READY;return true;
    default:return false;
    }
}
static bool voyage(campaign_flow_t *f,unsigned scene,unsigned route) {
    f->scene=scene;f->route=route;
    if(!campaign_path_build(f->side,route,&f->path)||
       !campaign_route_endpoints(f->side,route,&f->from,&f->to))return false;
    f->camera_from=f->camera;f->focus_step=0;f->destination_visible=false;
    campaign_motion_begin(&f->ship,&f->path);
    f->phase=CAMPAIGN_FLOW_SHIP_PREPARE;
    cinema(f,2);return true;
}
bool campaign_flow_begin(campaign_flow_t *f,unsigned side) {
    if(!f)return false;
    memset(f,0,sizeof(*f));
    if(side>=2)return false;
    f->side=side;f->scene=100;f->route=0;
    f->camera=f->camera_from=place(11);f->leader=place(11);f->leader_place=11;f->leader_alpha=128;
    if(!side) {
        if(!open_lancaster_routes(f,1))return false;
        return voyage(f,100,15);
    }
    if(!york_route(f,0))return false;
    f->phase=CAMPAIGN_FLOW_ROUTE_REVEAL;
    cinema(f,0);return true;
}
bool campaign_flow_cinema_done(campaign_flow_t *f,unsigned request) {
    if(!f || f->phase==CAMPAIGN_FLOW_OFF || request!=f->cinema_request || request==f->cinema_completed)return false;
    f->cinema_completed=request;return true;
}
bool campaign_flow_confirm_brest(campaign_flow_t *f) {
    if(f->phase!=CAMPAIGN_FLOW_BREST_WAIT||!f->destination_visible)return false;
    f->phase=CAMPAIGN_FLOW_BREST_TALK;cinema(f,2);
    return true;
}
static bool reveal(unsigned *point,uint16_t *rise,unsigned count) {
    /* Taku_Camp_3D_POLE forward path. The loop bound grows during the loop,
     * allowing the next pole's first rise in the same frame. */
    for(unsigned i=0;i<=*point;++i) {
        if(i==*point && rise[i]>=64 && *point<count)++*point;
        if(rise[i]<256)rise[i]+=16;
    }
    return *point==count&&rise[count]==256;
}
void campaign_flow_tick(campaign_flow_t *f) {
    if(!f)return;
    bool cinema_done=f->cinema_request==f->cinema_completed;
    if(!f->side&&(f->scene==101||(f->phase==CAMPAIGN_FLOW_ROUTE_REVEAL&&cinema_done)))
        for(unsigned i=0;i<CAMPAIGN_LANCASTER_ROUTES;++i)if(f->open_routes&(1u<<i)) {
            campaign_branch_t *b=&f->branches[i];
            if(b->rise[b->path.count]!=256&&reveal(&b->point,b->rise,b->path.count))
                f->reached|=1u<<b->place;
        }
    switch(f->phase) {
    case CAMPAIGN_FLOW_SHIP_PREPARE:
        if(f->leader_alpha)f->leader_alpha-=4;
        /* Preserve the original short-circuit: focus starts after fade-out. */
        if(!f->leader_alpha) {
            if(f->focus_step<256)f->focus_step+=16;
            f->camera=blend(f->camera_from,f->ship.position,f->focus_step);
            if(f->focus_step==256 && cinema_done)f->phase=CAMPAIGN_FLOW_SHIP_TRAVEL;
        }
        break;
    case CAMPAIGN_FLOW_SHIP_TRAVEL:
        campaign_motion_tick(&f->ship,&f->path);f->camera=f->ship.position;
        if(f->ship.done) {
            f->leader=place(f->to);f->leader_place=f->to;
            if(f->side)campaign_flow_event_begin(f,f->route==4?CAMPAIGN_YORK_AT_SEA:CAMPAIGN_YORK_LANDING);
            else {
                f->reached|=1u<<f->to;
                f->phase=CAMPAIGN_FLOW_ARRIVAL_REVEAL;
            }
        }
        break;
    case CAMPAIGN_FLOW_ARRIVAL_REVEAL:
        if(f->side) {
            if(!f->destination_visible)break;
            if(f->leader_alpha<128)f->leader_alpha+=4;
            else if(f->cinema_mode!=0)cinema(f,0);
            else if(cinema_done) {
                if(f->route==4) {
                    f->selectable=1u<<f->to;
                    f->phase=CAMPAIGN_FLOW_ROUTE_READY;f->scene=0;
                } else york_land_reveal(f,6);
            }
            break;
        }
        if(f->destination_visible) {
            f->leader_alpha+=4;
            if(f->leader_alpha==128) {
                if(f->scene==100) {f->phase=CAMPAIGN_FLOW_ARRIVAL_TEXT;cinema(f,3);}
                else {
                    f->scene=102;f->phase=CAMPAIGN_FLOW_ROUTE_REVEAL;
                    f->destination_visible=false;cinema(f,0);
                }
            }
        }
        break;
    case CAMPAIGN_FLOW_ARRIVAL_TEXT:
        if(f->arrival_text_complete && cinema_done) {f->scene=11020;f->phase=CAMPAIGN_FLOW_STORY_READY;}
        break;
    case CAMPAIGN_FLOW_STORY_READY:
        f->phase=CAMPAIGN_FLOW_BREST_PAN;cinema(f,1);break;
    case CAMPAIGN_FLOW_BREST_PAN:
        if(cinema_done&&f->picture_pan<640)f->picture_pan+=4;
        else if(cinema_done&&f->picture_pan==640) {
            f->phase=CAMPAIGN_FLOW_BREST_WAIT;f->destination_visible=false;
        }
        break;
    case CAMPAIGN_FLOW_BREST_TALK:
        if(f->story_complete&&cinema_done) {f->phase=CAMPAIGN_FLOW_BREST_EXIT;cinema(f,3);}
        break;
    case CAMPAIGN_FLOW_BREST_EXIT:
        if(cinema_done) {
            bool started=voyage(f,101,0);
            if(!started)f->phase=CAMPAIGN_FLOW_OFF;
        }
        break;
    case CAMPAIGN_FLOW_ROUTE_REVEAL:
        if(!f->side) {
            if(f->scene>102&&f->reveal_places&&f->focus_step<256) {
                campaign_point_t target={0,0};unsigned count=0;
                for(unsigned i=2;i<=CAMPAIGN_STONEHENGE;++i)if(f->reveal_places&(1u<<i)) {
                    campaign_point_t destination=place(i);
                    target.x+=destination.x;target.z+=destination.z;++count;
                }
                if(count) {
                    target.x/=count;target.z/=count;f->focus_step+=8;
                    f->camera=blend(f->camera_from,target,f->focus_step);
                }
                break;
            }
            if(cinema_done&&f->destination_visible) {
                f->selectable=f->reached&CAMPAIGN_LANCASTER_DUELS;
                f->phase=CAMPAIGN_FLOW_ROUTE_READY;
            }
            break;
        }
        /* Focus_move0: 16 increments toward source, then 33 evaluations
         * toward the mean destination (one destination in York scene100). */
        if(f->focus_phase==0) {
            f->focus_step+=16;f->camera=blend(f->camera_from,place(f->from),f->focus_step);
            if(f->focus_step==256) {f->focus_phase=1;f->focus_step=0;f->camera_from=f->camera;}
        } else if(f->focus_phase==1) {
            f->camera=blend(f->camera_from,place(f->to),f->focus_step);f->focus_step+=8;
            if(f->focus_step>256) {f->focus_step=0;f->focus_phase=2;}
        }
        if(cinema_done && !(f->reached&(1u<<f->to))&&reveal(&f->reveal_point,f->rise,f->path.count))
            f->reached|=1u<<f->to;
        /* A completed pole path requests the destination's reveal; the
         * place animation must finish before its encounter can be selected. */
        if(f->focus_phase==2 && (f->reached&(1u<<f->to)) && f->destination_visible) {
            f->selectable=1u<<f->to;f->phase=CAMPAIGN_FLOW_ROUTE_READY;
        }
        break;
    case CAMPAIGN_FLOW_LEADER_TRAVEL:
        /* York11->12 takes the original direct leader path: 16/1024 each
         * frame, with a separate 8/256 camera focus and window-close gate. */
        if(f->leader_step<1024)f->leader_step+=16;
        f->leader=blend(place(f->from),place(f->to),f->leader_step/4);
        if(f->focus_step<256)f->focus_step+=8;
        f->camera=blend(f->camera_from,place(f->to),f->focus_step);
        if(f->leader_step==1024 && f->focus_step==256 && f->window_closed)f->phase=CAMPAIGN_FLOW_ENCOUNTER_READY;
        break;
    default:break;
    }
}
bool campaign_flow_select(campaign_flow_t *f,unsigned selected) {
    if(!f || f->phase!=CAMPAIGN_FLOW_ROUTE_READY || selected>=22 || !(f->selectable&(1u<<selected)))return false;
    f->from=f->leader_place;
    f->to=selected;
    f->camera_from=f->camera;f->focus_step=0;f->leader_step=0;f->window_closed=false;
    f->phase=CAMPAIGN_FLOW_LEADER_TRAVEL;return true;
}
bool campaign_flow_encounter(const campaign_flow_t *f,campaign_encounter_t *out) {
    if(!f || !out || f->phase!=CAMPAIGN_FLOW_ENCOUNTER_READY)return false;
    unsigned stage=campaign_duelist_stage(f->side,f->to,f->defeated);
    if(!stage)return false;
    unsigned cpu=1000+stage;
    *out=(campaign_encounter_t){.arena=f->to,.stage=stage,.side=f->side,
        .menu3_deck=f->side?cpu:1100,.menu4_deck=f->side?1100:cpu,.mode=1,.param=0};
    return true;
}
bool campaign_flow_cancel_selection(campaign_flow_t *f) {
    if(!f || (f->phase!=CAMPAIGN_FLOW_LEADER_TRAVEL && f->phase!=CAMPAIGN_FLOW_ENCOUNTER_READY))return false;
    f->phase=CAMPAIGN_FLOW_ROUTE_READY;f->camera=f->camera_from=place(f->to);
    f->leader=place(f->from);f->leader_step=f->focus_step=0;f->window_closed=false;
    return true;
}
