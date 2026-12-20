/* Scene cue order, independent of a real AICA device. */
#include "campaign_scene.h"
#include <assert.h>
#include <stdio.h>
static unsigned stops,thunder;
void campaign_map_reset(void) {}
void platform_event(const char *name,int value) {(void)name;(void)value;}
void platform_music(int id,int play) {
    assert(id==25&&!play&&!stops&&!thunder);
    assert(campaign_scene()->step==5&&campaign_scene()->zoom<2000);
    ++stops;
}
void SzSound_PlaySE(s32 bank,s32 id) {
    assert(stops==1&&bank==0&&id==(thunder?35:34));++thunder;
}
int main(void) {
    campaign_scene_init();
    for(unsigned i=0;i<1000;++i)campaign_scene_tick(true);
    assert(stops==1&&thunder==2&&campaign_scene()->step==11);
    puts("DOTR CAMPAIGN AUDIO CUE PASS preload_before_thunder=1 no_immediate_stop=1 thunder_pair_once=1");
}
