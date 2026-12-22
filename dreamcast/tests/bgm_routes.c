/* SH-4 control: real mode selector, game mailbox and compiled ACX admission.
 * No disk playback; model the KOSdec owner reaching BUFFERING or HELD. */
#include "dreamcast/bgm.h"
#include "dreamcast/sound_state.h"
extern void SzGame_ReqBGM(int, int);
extern int SzSound_PlayBGM(int, int);
int gameState[84], soundOutRelated=1, g_SDBuffer=1;
static dotr_sound_state_t mailbox;
int *g_SDValue=(int *)&mailbox;
volatile unsigned checks, failures;
static unsigned fades;
void __wrap_dotr_bgm_fade(int step, int up) {
    ++fades;
    if(step!=256 || up) ++failures;
}
int __wrap_dotr_bgm_stop(void) { ++failures; return 0; }
static void check(int ok) { ++checks; failures+=!ok; }
static void request(int mode,int cue) {
    dotr_sound_state_t *state=&mailbox;
    state->flags=1; state->services=2; state->current=-1; state->next=-1;
    fades=0;
    SzGame_ReqBGM(mode,0);
    check(state->next==cue && state->action==1 && state->phase==100 && fades==1);
    state->current=cue;
    state->phase=2;
    SzGame_ReqBGM(mode,1);
    check(state->action==2 && state->phase==2 && fades==1);
    state->phase=0; state->action=4; state->flags=1;
    SzGame_ReqBGM(mode,1);
    check(state->action==2 && state->phase==0 && fades==1 && state->flags==1);
}
__attribute__((noinline)) int route_result(void) { return failures!=0; }
int main(void) {
    static const int places[]={17,18,15,14,16,20,21,13,22,19};
    static const int stages[]={2,2,1,19,20,22,21}, songs[]={8,9,10,11,12,40,44};
    request(0,7); request(1,7);
    request(6,5); request(7,5); request(8,41); request(9,3); request(10,2); request(15,21);
    for(int i=0;i<10;++i) {
        gameState[332/4]=i;
        request(5,places[i]);
    }
    for(int i=0;i<7;++i) {
        gameState[316/4]=stages[i];
        gameState[320/4]=i==1;
        for(int j=0;j<4;++j) request(1000*j+1,1000*j+songs[i]);
    }
    for(int i=0;i<=45;++i) {
        int present=i>=2 && i<=44 && i!=6 && i!=39;
        check(SzSound_PlayBGM(i,1)==present);
        int variants=(i>=8 && i<=12) || i==40 || i==44;
        for(int k=1;k<=4;++k) check(dotr_bgm_has_cue(i+1000*k)==(variants && k<4));
    }
    fades=0;
    SzGame_ReqBGM(-1,1); SzGame_ReqBGM(-2,1);
    check(fades==2);
    check(!dotr_bgm_has_cue(-1) && !dotr_bgm_has_cue(0x23a7));
    return route_result();
}
