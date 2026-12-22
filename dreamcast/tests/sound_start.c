/* Run the actual SzSound and SD startup down to its device/service calls.
 * Controlled transport records commands; nothing here renders audio. */
#include "common.h"
#include <stdarg.h>
static volatile unsigned cases,failures;
_Alignas(32) u8 dotr_sd_work[0x2a80+32];
s32 *g_SDValue, g_SDBuffer;
static unsigned enabled,init,files,thread,dma,n;
static int ops[32],arg0[32],arg1[32];
extern unsigned char soundState[];
extern char *seGroupFileNames[4];
static void check(int truth) { ++cases; failures+=!truth; }
unsigned char *dotr_disc_env(const char *k) {
    if(__builtin_strcmp(k,"SDDIR")) ++failures;
    return enabled ? (unsigned char *)"SOUND/" : NULL;
}
int snd_init(void) {return ++init==1 ? -1 : 0;}
s32 SDRPC_SendCommand(s32 op,...) {
    if(n>=32) {++failures;return 0;}
    va_list a;va_start(a,op);
    ops[n]=op;
    if(op!=0xf005) arg0[n]=va_arg(a,int);
    if(op==0x5f10 || op==0x5f12 || op==0x5005) arg1[n]=va_arg(a,int);
    va_end(a);++n;return 1;
}
s32 SD_vInitializeFileHandler(void) { ++files; return 1; }
void SD_vInitSDThread(void) { ++thread; }
void SD_vInitializeAutoDMA(void) { ++dma; }
__attribute__((noinline)) int dotr_sound_result(void) {return failures!=0;}
int main(void) {
    SzSound_Init(); check(!SzSound_IsStandby() && !init && !n);
    enabled=1; SzSound_Init();
    check(!SzSound_IsStandby() && init==1 && files==1 && !thread && !dma && !n);
    SzSound_Init();
    check(SzSound_IsStandby() && init==2 && files==2 && thread==1 && dma==1);
    check(g_SDValue==(s32 *)dotr_sd_work && g_SDBuffer==(s32)(dotr_sd_work+0x2a80));
    check(n==17 && ops[0]==0xf005 && ops[1]==0xf002 && arg0[1]==0xc1800);
    int banks=1;
    for(int i=0;i<12;i++) banks &= ops[2+i]==0x5f10 && arg0[2+i]==i;
    check(banks && arg1[2]==0x5010 && arg1[13]==0x107810);
    check(ops[14]==0x5f12 && arg0[14]==0x150000 && arg1[14]==0x38000);
    check(ops[15]==0x5005 && arg0[15]==128 && arg1[15]==128);
    check(ops[16]==0xf003 && arg0[16]==0 && (soundState[8]&3)==3);
    check(((s16 *)soundState)[0]==-1 && ((s16 *)soundState)[3]==-1);
    check(!__builtin_strcmp(seGroupFileNames[0],"system/system%d.grp") &&
          !__builtin_strcmp(seGroupFileNames[1],"card/card%02d.grp") &&
          !__builtin_strcmp(seGroupFileNames[2],"m%03d/m%03d.grp") &&
          seGroupFileNames[2]==seGroupFileNames[3]);
    check(SzSound_SetOutput(0) && ops[17]==0xf003 && arg0[17]==1 &&
          (soundState[8]&3)==1 && g_SDValue[0x2a6c/4]==1);
    check(g_SDValue[0]==0xa1 && g_SDValue[1]==0xe && g_SDValue[0x1dc/4]==-1);
    SzSound_Term(); check(!SzSound_IsStandby() && ops[18]==0xf004);
    SzSound_Term(); check(n==19);
    return dotr_sound_result();
}
