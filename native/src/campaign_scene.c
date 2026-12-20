/* Scene 10020 event steps 2..6 and camera mode 1, adapted from tkcamp.c
 * and taku_camp_act.c, plus 10040's camera/cloud steps before dialogue.
 * C401 and dialogue use separate native providers. */
#include "campaign_scene.h"
#include "campaign_map.h"
#include <string.h>
static campaign_scene_t scene;
static bool opening_music_prepared;
static unsigned animation_elapsed=33334,animation_phase;
/* Camera, cover, C400 and C401 share one 30 Hz scene clock. Advancing the
 * camera per rendered frame while the clouds use wall time breaks the reveal. */
void campaign_scene_elapsed(unsigned microseconds) {
    animation_elapsed=microseconds>100000?100000:microseconds;
}
void campaign_scene_shutdown(void) {c400_reset();c401_reset();campaign_map_reset();}
void campaign_scene_init(void) {
    campaign_scene_shutdown();
    memset(&scene,0,sizeof(scene));animation_phase=0;opening_music_prepared=false; scene.scene=10020; scene.zoom=4096;
    scene.cloud=4096; scene.camera_mode=1; c400_init(1);c401_prepare();
}
const campaign_scene_t *campaign_scene(void) { return &scene; }
void campaign_scene_dialogue(unsigned id) {scene.scene=id;scene.camera_mode=3;}
void campaign_scene_resume_allegiance(void) {
    campaign_scene_shutdown();
    animation_phase=0;
    scene=(campaign_scene_t){.scene=10090,.step=11,.camera_mode=3,.reached_next=true};
}
void campaign_scene_map_entry(void) {
    campaign_scene_shutdown();
    scene.scene=100;scene.step=12;scene.camera_mode=0;scene.zoom=scene.cloud=0;
}
static void campaign_scene_step(bool narration_done) {
    scene.frame++;
    c401_tick();
    if(narration_done && scene.step==0) {scene.step=3; platform_event("CAMPAIGN_REVEAL",10020);}
    else if(scene.step==3) scene.step=4;
    else if(scene.step==4) scene.step=5;
    else if(scene.step==5 && scene.zoom<80) scene.step=6;
    else if(scene.step==6 && scene.cloud==4096) {
        scene.scene=10040; scene.camera_mode=2; scene.reached_next=true; scene.step=7;
        scene.zoom=4096;
        c401_init(401);platform_event("CAMPAIGN_C401_START",10040);
    }
    else if(scene.step==7 && scene.cloud==0) {
        SzSound_PlaySE(0,0x22);SzSound_PlaySE(0,0x23);scene.step=8;
    }
    else if(scene.step==8 && scene.zoom==0)scene.step=9;
    else if(scene.step==9 && scene.cloud==4096)scene.step=10;
    else if(scene.step==10 && scene.cloud==0) {
        scene.step=11;
        platform_event("CAMPAIGN_STONE_VIEW",10040);
    }
    /* Preload plus the source's 256-frame fade; this is not an immediate stop. */
    if(scene.step==5&&scene.zoom<2000&&!opening_music_prepared) {
        platform_music(25,0);opening_music_prepared=true;platform_event("CLOUD_MUSIC_PREPARE",scene.zoom);
    }
    if(scene.step>=4 && scene.step<=6) { scene.zoom-=16; if(scene.zoom<0)scene.zoom=0; }
    if(scene.step==5) {scene.cloud-=16;if(scene.cloud<0)scene.cloud=0;}
    if(scene.step==6) {scene.cloud+=1024;if(scene.cloud>4096)scene.cloud=4096;}
    if(scene.step==7) {scene.cloud-=256;if(scene.cloud<0)scene.cloud=0;}
    if(scene.step==8) {scene.zoom-=256;if(scene.zoom<0)scene.zoom=0;}
    if(scene.step==9) {scene.cloud+=1024;if(scene.cloud>4096)scene.cloud=4096;}
    if(scene.step==10) {scene.cloud-=32;if(scene.cloud<0)scene.cloud=0;}
    if(scene.camera_mode==1)scene.spin=(scene.spin-0x300)&0xffff;
    c400_tick(scene.step>=4&&scene.step<=6);
}
void campaign_scene_tick(bool narration_done) {
    animation_phase+=animation_elapsed*30;
    while(animation_phase>=1000000) {
        animation_phase-=1000000;
        campaign_scene_step(narration_done);
    }
}
