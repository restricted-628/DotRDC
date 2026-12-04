/* Retail wrapper -> SH-4 SD packing. Only the transport is observed here;
 * no IOP, AICA voice admission, or audible sample is simulated. */
#include "common.h"
#include <stdarg.h>
extern u8 soundState[];
s32 *g_SDValue, g_SDBuffer;
static s32 state[4];
static unsigned commands, opcode, arg[4];
static volatile unsigned cases, failures;
static void check(int ok) { ++cases; failures += !ok; }
s32 SDRPC_SendCommand(s32 op, ...) {
    va_list ap; va_start(ap,op);
    unsigned n=op==0x5210?4:op==0x5220||op==0x5201?2:0;
    for(unsigned i=0;i<n;++i) arg[i]=(unsigned)va_arg(ap,int);
    va_end(ap); ++commands;opcode=op;return 1;
}
__attribute__((noinline)) int dotr_cue_result(void) { return failures!=0; }
int main(void) {
    s16 *slots=(s16 *)soundState;
    g_SDValue=state; g_SDBuffer=1; state[0]=0x81;state[1]=4;
    slots[0]=0;slots[1]=-1;
    soundState[8]=0;
    check(!SzSound_PlaySE(0,3) && !commands);
    soundState[8]=1;
    check(!SzSound_PlaySE(1,3) && !commands);
    check(!SzSound_StereoPlaySE(4,34,35) && !commands);
    state[0]|=0x4000;
    check(!SzSound_PlaySE(0,3) && !commands);
    state[0]&=~0x4000;
    check(SzSound_PlaySE(0,3) && commands==1 && opcode==0x5220 && arg[0]==0x030300 && !arg[1]);
    check(SzSound_PlaySE(0,0x8003) && commands==2 && opcode==0x5220 && arg[0]==0x030300 && arg[1]==0x01000000);
    check(SzSound_StereoPlaySE(0,34,35) && commands==3 && opcode==0x5210 && !arg[0] && arg[1]==34 && arg[2]==35 && !arg[3]);
    check(SzSound_StereoPlaySE(0,36,37) && commands==4 && opcode==0x5210 && arg[1]==36 && arg[2]==37);
    SD_SEPlayWithParam6(2,0x45,0xa1,0xc2,1,3);
    check(commands==5 && opcode==0x5220 && arg[0]==0x01454502 && arg[1]==0x03422101);
    check(SzSound_StopSE(0,3) && commands==6 && opcode==0x5201 && !arg[0] && arg[1]==3);
    check(SzSound_StopSE(0,-1) && commands==7 && opcode==0x5201 && !arg[0] && arg[1]==~0u);
    SD_SEStopAll();check(commands==8 && opcode==0x5202);
    state[1]=0;SD_SEPlay2(0,34,35);check(commands==8);
    state[1]=4; state[0]&=~0x80;SD_SEPlayOnlyOnce(0,3,1);check(commands==8);
    return dotr_cue_result();
}
