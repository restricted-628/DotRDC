/* Exercise game-facing output and suspend changes. Only the two native
 * consumers are observed; no IOP command provider is linked. */
#include "common.h"
#include "dreamcast/sfx_device.h"
#include "dreamcast/bgm.h"

extern u8 soundState[];
s32 *g_SDValue, g_SDBuffer;
static s32 work[0x2a80/4];
static unsigned events, play_count, mode, bad, stage;
static volatile unsigned cases, failures;
static void check(int ok) { ++cases; failures+=!ok; }
int dotr_sfx_play(unsigned slot,unsigned cue,unsigned second,unsigned volume,
                  unsigned pan,unsigned send,int once,int mono) {
    bad|=slot!=1 || cue!=3 || second!=(play_count?4:3) || send || once;
    if (!play_count) bad|=volume!=(128|20) || pan!=95;
    mode=mono; ++play_count; return 1;
}
void dotr_bgm_source_level(int level,int slew) {
    bad|=stage!=0 || level || slew; stage=1; ++events;
}
void dotr_bgm_fade(int step,int up) {
    bad|=stage!=1 || step!=0x7fff || !up; stage=2; ++events;
}
void dotr_bgm_suspend(int on) {
    bad|=(on ? stage!=2 : stage!=3); ++stage; ++events;
}
__attribute__((noinline)) int dotr_control_result(void) { return failures!=0; }
int main(void) {
    g_SDValue=work; g_SDBuffer=1; work[0]=0x81; work[1]=6;
    soundState[8]=0;
    check(!SzSound_SetOutput(0) && work[0x2a6c/4]==0);
    soundState[8]=1;
    check(SzSound_SetOutput(0) && work[0x2a6c/4]==1);
    SD_SEPlayWithParam6(1,3,20,95,0,0);
    check(play_count==1 && mode==1 && !bad);
    check(SzSound_SetOutput(1) && work[0x2a6c/4]==0);
    SD_SEPlay2(1,3,4);
    check(play_count==2 && mode==0 && !bad && !events);
    SD_SuspendSoundSystem(1); check(stage==3 && events==3 && !bad);
    SD_SuspendSoundSystem(0); check(stage==4 && events==4 && !bad);
    return dotr_control_result();
}
