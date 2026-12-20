#include "campaign_scene.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) {printf("DOTR CAMPAIGN TEST FAIL line=%d: %s\n",__LINE__,#x);return 1;} } while(0)
int campaign_selftest(void) {
    /* Same wall time at 15/30/60 rendered FPS must produce the same cloud
     * cohorts and rotation, including integer-microsecond rounding. */
    c400_quad_t reference[768];bool present[768];unsigned spin=0;
    const unsigned rates[]={30,60,15};
    for(unsigned r=0;r<3;++r) {
        campaign_scene_init();unsigned last=0;
        for(unsigned i=1;i<=rates[r];++i) {
            unsigned now=i*1000000/rates[r];campaign_scene_elapsed(now-last);last=now;
            campaign_scene_tick(false);
        }
        if(!r)spin=campaign_scene()->spin;else CHECK(campaign_scene()->spin==spin);
        for(unsigned i=0;i<768;++i) {
            c400_quad_t quad={0};bool visible=c400_quad(i,&quad);
            if(!r) {reference[i]=quad;present[i]=visible;}
            else {CHECK(visible==present[i]);if(visible)CHECK(!memcmp(&quad,&reference[i],sizeof(quad)));}
        }
    }
    CHECK(spin==((0u-30*0x300)&0xffff));campaign_scene_elapsed(33334);
    /* The reveal must be identical at different presentation rates, not just
     * cloud rotation. Compare every whole second including the C401 handoff. */
    campaign_scene_t timeline[15];unsigned flashes[15];bool clouds[15],bolts[15];
    for(unsigned r=0;r<3;++r) {
        campaign_scene_init();unsigned last=0;
        for(unsigned i=1;i<=rates[r]*15;++i) {
            unsigned now=i*1000000/rates[r];campaign_scene_elapsed(now-last);last=now;
            campaign_scene_tick(true);
            if(i%rates[r])continue;
            unsigned second=i/rates[r]-1;
            if(!r) {timeline[second]=*campaign_scene();flashes[second]=c401_flash_alpha();
                clouds[second]=c400_active();bolts[second]=c401_active();}
            else {CHECK(!memcmp(&timeline[second],campaign_scene(),sizeof(*campaign_scene())));
                CHECK(flashes[second]==c401_flash_alpha()&&clouds[second]==c400_active()&&bolts[second]==c401_active());}
        }
    }
    campaign_scene_elapsed(33334);
    campaign_scene_init();c401_init(401);
    CHECK(c400_active() && c401_active());
    for(unsigned i=0;i<32;++i) {c400_tick(true);c401_tick();}
    CHECK(c400_active() && c401_active());
    c401_quad_t ribbon;CHECK(c401_quad(0,&ribbon));
    campaign_scene_shutdown();CHECK(!c400_active() && !c401_active());
    campaign_scene_init();
    for(int i=0;i<60;++i)campaign_scene_tick(false);
    CHECK(campaign_scene()->scene==10020 && campaign_scene()->zoom==4096 && campaign_scene()->cloud==4096);
    c400_quad_t q;unsigned visible=0;
    for(unsigned i=0;i<768;++i)if(c400_quad(i,&q)) {
        visible++;for(unsigned k=0;k<4;++k)CHECK(isfinite(q.x[k])&&isfinite(q.y[k])&&q.u[k]>=0&&q.u[k]<=1&&q.v[k]>=0&&q.v[k]<=1);
    }
    CHECK(visible>0 && visible<=640);
    campaign_scene_tick(true);CHECK(campaign_scene()->step==3);
    bool exposed=false,cleared_during_descent=false;
    for(int i=0;i<300&&!campaign_scene()->reached_next;++i) {
        campaign_scene_tick(true);
        const campaign_scene_t *s=campaign_scene();
        CHECK(s->zoom>=0&&s->zoom<=4096&&s->cloud>=0&&s->cloud<=4096);
        if(s->cloud<128)exposed=true;
        if(!c400_active()&&s->scene==10020&&s->zoom>0)cleared_during_descent=true;
    }
    CHECK(exposed&&cleared_during_descent&&campaign_scene()->reached_next&&campaign_scene()->scene==10040);
    for(int i=0;i<180;++i)campaign_scene_tick(true);
    CHECK(campaign_scene()->camera_mode==2 && campaign_scene()->zoom==0 && campaign_scene()->cloud==0 && campaign_scene()->step==11);
    for(unsigned i=0;i<768;++i)CHECK(!c400_quad(i,&q));
    c400_init(1);c400_tick(false);c400_quad_t before,after;
    unsigned particle=0;
    while(particle<768 && !c400_quad(particle,&before))++particle;
    CHECK(particle<768);
    for(int i=0;i<160;++i)c400_tick(true);
    for(unsigned i=0;i<768;++i)CHECK(!c400_quad(i,&after));
    campaign_scene_init();CHECK(campaign_scene()->zoom==4096&&!campaign_scene()->reached_next);
    puts("DOTR CAMPAIGN TEST PASS: camera descent, cloud uncover/recover, 10040 handoff, C400 cohorts and retirement");
    return 0;
}
