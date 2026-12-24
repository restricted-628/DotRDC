#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dreamcast/sfx_voice.h"

int main(void) {
    struct dotr_voice v[DOTR_SFX_PORTS]={0};
    uint8_t p[6]={0,0,12,0};
    for(int i=0;i<28;i++) {
        assert(dotr_voice_choose(v,2,i,p,0).target==i);
        dotr_voice_started(v+i,2,i,p);
    }
    assert(dotr_voice_choose(v,3,0,p,0).target==-1); /* all ages 0xffff */
    dotr_voice_tick(v);
    v[15].age=5;v[20].age=5;
    assert(dotr_voice_choose(v,3,0,p,0).target==15);
    v[4].priority=9;v[5].priority=v[8].priority=7;
    assert(dotr_voice_choose(v,3,0,p,0).target==5);
    v[24].used=0; assert(dotr_voice_choose(v,3,0,p,0).target==24);
    p[3]=0x21;v[7].group=v[12].group=v[22].group=1;
    struct dotr_voice_plan r=dotr_voice_choose(v,3,0,p,0);
    assert(r.target==7 && r.stop_others==((1u<<12)|(1u<<22)));
    r=dotr_voice_choose(v,2,27,p,1);
    assert(r.target==-1 && !r.stop_others);
    p[3]=0x20;v[15].cue=0;
    assert(dotr_voice_choose(v,2,0,p,0).target==15);
    memset(v,0,sizeof v);
    for(int i=0;i<6;i++) dotr_voice_started(v+i,0,i,p);
    dotr_voice_started(v+6,1,0,p);
    assert(dotr_voice_stop_mask(v,-1,-1)==0x70);
    assert(dotr_voice_stop_mask(v,0,-1)==0x3f);
    assert(dotr_voice_stop_mask(v,1,0)==0x40);
    v[2].age=0;dotr_voice_tick(v);assert(!v[2].age && v[1].age==65534);
    for(int n=0;n<128;n++) for(int f=0;f<128;f++) {
        int shift=(int)floor((n-60)/12.0);
        unsigned t=(unsigned)(4096*exp2(((n-60-12*shift)*128+f)/1536.0));
        unsigned prior=(uint16_t)(shift<0?t>>-shift:t<<shift)*147u/160u;
        assert(dotr_voice_hz(n,f)==(prior*48000u+2048u)/4096u);
    }
    puts("SFX 28-port selection, stop masks and 16384 pitch cases PASS");
}
