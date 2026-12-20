#include "campaign_flow.h"
#include "route_data.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do {if(!(x)){printf("DOTR FLOW TEST FAIL line=%d: %s\n",__LINE__,#x);return 1;}}while(0)
#ifdef DOTR_ROUTE_REFERENCE
/* Pinned recovered implementation as an independent host-only oracle. */
typedef float f32;typedef int s32;typedef short s16;
static float func_001A6C48(float x,float y) {return powf(x,y);}
static float func_001A6C60(float x) {return sqrtf(x);}
static int func_001A22C0(float x) {return (int)x;}
float func_0021C320(float,float,float,float,float);
void tri_diag(float *,float *,float *,float *,float *,int);
#include "route_reference.inc"
#endif
static int path_test(void) {
    unsigned active=0,empty=0;
#ifdef DOTR_ROUTE_REFERENCE
    float error=0;
#endif
    for(unsigned side=0;side<2;++side)for(unsigned route=0;route<16;++route) {
        campaign_path_t p;const route_source_t *s=&route_sources[side][route];
        bool built=campaign_path_build(side,route,&p);
        if(!s->count) {CHECK(!built && !p.count);++empty;continue;}
        ++active;CHECK(built && p.count>0 && p.count<CAMPAIGN_PATH_CAPACITY);
        CHECK(p.point[0].x==s->points[0] && p.point[0].z==s->points[1]);
        for(unsigned i=0;i<=p.count;++i)CHECK(isfinite(p.point[i].x)&&isfinite(p.point[i].z));
#ifdef DOTR_ROUTE_REFERENCE
        float x[64]={0},z[64]={0},points[32],weights[16];short count=-1;
        for(unsigned i=0;i<32;++i)points[i]=(float)s->points[i];
        for(unsigned i=0;i<16;++i)weights[i]=1;
        route_reference_spline(x,z,&count,points,weights,s->count,s->mode,4.0f);
        CHECK(count==(int)p.count);
        for(unsigned i=0;i<=p.count;++i) {
            float e=fmaxf(fabsf(p.point[i].x-x[i]),fabsf(p.point[i].z-z[i]));
            if(e>error)error=e;CHECK(e<0.0002f);
        }
#endif
        campaign_motion_t m;campaign_motion_begin(&m,&p);
        for(unsigned i=0;i<4*p.count;++i) {CHECK(!m.done);campaign_motion_tick(&m,&p);}
        CHECK(!m.done && m.point==p.count && !m.fraction);
        campaign_motion_tick(&m,&p);CHECK(m.done);
        CHECK(m.position.x==p.point[p.count].x && m.position.z==p.point[p.count].z);
        campaign_motion_t end=m;
        for(unsigned i=0;i<100;++i)campaign_motion_tick(&m,&p);
        CHECK(memcmp(&end,&m,sizeof(m))==0);
    }
    CHECK(active==28 && empty==4);
    campaign_path_t p;memset(&p,0xff,sizeof(p));CHECK(!campaign_path_build(2,0,&p)&&!p.count);
    CHECK(!campaign_path_build(0,16,&p)&&!campaign_path_build(0,0,NULL));
    unsigned a=99,b=99;CHECK(!campaign_route_endpoints(1,12,&a,&b)&&a==99&&b==99);
#ifdef DOTR_ROUTE_REFERENCE
    printf("DOTR ROUTE TEST PASS active=%u empty=%u reference_max_error=%f\n",active,empty,(double)error);
#else
    printf("DOTR ROUTE TEST PASS active=%u empty=%u motion_endpoints=28\n",active,empty);
#endif
    return 0;
}
static int lancaster_test(void) {
    campaign_flow_t f;CHECK(campaign_flow_begin(&f,0));
    CHECK(f.scene==100 && f.route==15 && f.from==11 && f.to==0 && f.cinema_mode==2);
    CHECK(f.camera.x==-35 && f.camera.z==105);
    for(unsigned i=0;i<31;++i)campaign_flow_tick(&f);
    CHECK(f.leader_alpha==4 && !f.focus_step);
    for(unsigned i=0;i<100;++i)campaign_flow_tick(&f);
    CHECK(f.phase==CAMPAIGN_FLOW_SHIP_PREPARE && f.focus_step==256 && !f.reached);
    CHECK(!campaign_flow_cinema_done(&f,0)&&!campaign_flow_cinema_done(&f,2));
    CHECK(campaign_flow_cinema_done(&f,1)&&!campaign_flow_cinema_done(&f,1));
    campaign_flow_tick(&f);CHECK(f.phase==CAMPAIGN_FLOW_SHIP_TRAVEL);
    for(unsigned i=0;i<4*f.path.count;++i) {campaign_flow_tick(&f);CHECK(!f.reached);}
    campaign_flow_tick(&f);CHECK(f.phase==CAMPAIGN_FLOW_ARRIVAL_REVEAL && f.reached==1);
    for(unsigned i=0;i<100;++i)campaign_flow_tick(&f);
    CHECK(!f.leader_alpha && f.phase==CAMPAIGN_FLOW_ARRIVAL_REVEAL);
    f.destination_visible=true;
    for(unsigned i=0;i<32;++i)campaign_flow_tick(&f);
    CHECK(f.phase==CAMPAIGN_FLOW_ARRIVAL_TEXT && f.leader_alpha==128 && f.cinema_request==2 && f.cinema_mode==3);
    CHECK(!campaign_flow_cinema_done(&f,1));f.arrival_text_complete=true;
    for(unsigned i=0;i<100;++i)campaign_flow_tick(&f);
    CHECK(f.scene==100 && !campaign_flow_select(&f,0));
    CHECK(campaign_flow_cinema_done(&f,2));campaign_flow_tick(&f);
    CHECK(f.phase==CAMPAIGN_FLOW_STORY_READY && f.scene==11020);
    campaign_flow_tick(&f);
    CHECK(f.phase==CAMPAIGN_FLOW_BREST_PAN&&f.cinema_mode==1);
    for(unsigned i=0;i<10;++i)campaign_flow_tick(&f);
    CHECK(!f.picture_pan);
    CHECK(campaign_flow_cinema_done(&f,3));
    for(unsigned i=0;i<160;++i)campaign_flow_tick(&f);
    CHECK(f.picture_pan==640&&f.phase==CAMPAIGN_FLOW_BREST_PAN);
    campaign_flow_tick(&f);
    CHECK(f.phase==CAMPAIGN_FLOW_BREST_WAIT&&f.cinema_mode==1);
    CHECK(!campaign_flow_confirm_brest(&f));
    for(unsigned i=0;i<120;++i)campaign_flow_tick(&f);
    CHECK(f.picture_pan==640&&f.phase==CAMPAIGN_FLOW_BREST_WAIT);
    f.destination_visible=true;
    CHECK(campaign_flow_confirm_brest(&f));
    CHECK(f.phase==CAMPAIGN_FLOW_BREST_TALK&&f.cinema_mode==2);
    f.story_complete=true;CHECK(campaign_flow_cinema_done(&f,4));
    campaign_flow_tick(&f);
    CHECK(f.phase==CAMPAIGN_FLOW_BREST_EXIT&&f.cinema_mode==3);
    CHECK(campaign_flow_cinema_done(&f,5));campaign_flow_tick(&f);
    CHECK(f.scene==101&&f.route==0&&f.from==0&&f.to==1);
    CHECK(campaign_flow_cinema_done(&f,6));
    for(unsigned i=0;i<512&&f.phase!=CAMPAIGN_FLOW_ARRIVAL_REVEAL;++i)campaign_flow_tick(&f);
    CHECK(f.phase==CAMPAIGN_FLOW_ARRIVAL_REVEAL&&f.ship.done&&f.to==1);
    f.destination_visible=true;
    for(unsigned i=0;i<32;++i)campaign_flow_tick(&f);
    CHECK(f.scene==102&&f.phase==CAMPAIGN_FLOW_ROUTE_REVEAL);
    CHECK(!campaign_flow_select(&f,2)&&!campaign_flow_select(&f,8));
    CHECK(campaign_flow_cinema_done(&f,7));f.destination_visible=true;
    campaign_flow_tick(&f);
    CHECK(f.selectable==((1u<<2)|(1u<<8))&&f.phase==CAMPAIGN_FLOW_ROUTE_READY);
    for(unsigned place=2;place<=8;place+=6) {
        CHECK(campaign_flow_select(&f,place));
        f.window_closed=true;for(unsigned i=0;i<64;++i)campaign_flow_tick(&f);
        campaign_encounter_t e;CHECK(campaign_flow_encounter(&f,&e));
        CHECK(e.side==0&&e.arena==place&&e.stage==(place==2?2:3)&&e.menu3_deck==1100&&e.menu4_deck==1000+e.stage);
        CHECK(campaign_flow_cancel_selection(&f));
        CHECK(f.selectable==((1u<<2)|(1u<<8)));
    }
    return 0;
}
static int york_test(bool early_cinema) {
    campaign_flow_t f;CHECK(campaign_flow_begin(&f,1));
    CHECK(f.route==0 && f.from==11 && f.to==12 && f.cinema_mode==0);
    if(early_cinema)CHECK(campaign_flow_cinema_done(&f,1));
    for(unsigned i=0;i<49;++i) {
        CHECK(!campaign_flow_select(&f,12));campaign_flow_tick(&f);
        if(i==14)CHECK(f.focus_phase==0);
        if(i==15)CHECK(f.focus_phase==1 && !f.focus_step);
    }
    CHECK(f.focus_phase==2 && f.camera.x==-15 && f.camera.z==100);
    if(!early_cinema) {
        CHECK(f.phase==CAMPAIGN_FLOW_ROUTE_REVEAL && !f.reached);
        CHECK(campaign_flow_cinema_done(&f,1));
        unsigned frames=16+4*f.path.count;
        for(unsigned i=0;i<frames-1;++i) {campaign_flow_tick(&f);CHECK(!f.reached);}
        campaign_flow_tick(&f);
    }
    CHECK(f.phase==CAMPAIGN_FLOW_ROUTE_REVEAL && f.reached==(1u<<12));
    for(unsigned i=0;i<100;++i)campaign_flow_tick(&f);
    CHECK(!campaign_flow_select(&f,12));
    f.destination_visible=true;campaign_flow_tick(&f);
    CHECK(f.phase==CAMPAIGN_FLOW_ROUTE_READY);
    CHECK(!campaign_flow_select(&f,0)&&!campaign_flow_select(&f,31)&&!campaign_flow_select(&f,99));
    CHECK(campaign_flow_select(&f,12)&&!campaign_flow_select(&f,12));
    campaign_encounter_t e={0};
    for(unsigned i=0;i<64;++i) {CHECK(!campaign_flow_encounter(&f,&e));campaign_flow_tick(&f);}
    CHECK(f.leader_step==1024 && f.leader.x==-15 && f.leader.z==100 && f.focus_step==256);
    CHECK(f.phase==CAMPAIGN_FLOW_LEADER_TRAVEL && !campaign_flow_encounter(&f,&e));
    f.window_closed=true;campaign_flow_tick(&f);CHECK(campaign_flow_encounter(&f,&e));
    CHECK(e.arena==12&&e.stage==11&&e.side==1&&e.menu3_deck==1011&&e.menu4_deck==1100&&e.mode==1&&e.param==0);
    CHECK(f.scene==100 && f.reached==(1u<<12)); /* no invented battle result */
    CHECK(!campaign_flow_begin(&f,2)&&f.phase==CAMPAIGN_FLOW_OFF);
    CHECK(!campaign_flow_cinema_done(&f,0)&&!campaign_flow_encounter(&f,&e));
    return 0;
}
int campaign_flow_selftest(void) {
    if(path_test() || lancaster_test() || york_test(false) || york_test(true))return 1;
    puts("DOTR FLOW TEST PASS: scene100 branches, cinema gates, arrival, route reveal, leader movement, encounter request");return 0;
}
