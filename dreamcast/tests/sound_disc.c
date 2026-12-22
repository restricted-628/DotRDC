/* Real startup and CD transport. This probe only records the device commands. */
#include "common.h"
#include "dreamcast/file_disc.h"
#include "sound_oracle.h"
#ifdef DOTR_DC_ADX_BGM
#include "dreamcast/bgm.h"
extern int snd_stream_init_ex(int,int);
extern void thd_sleep(unsigned);
extern void vid_waitvbl(void);
static void gain_tick(void) {
    vid_waitvbl();
    SzSound_VSync();
}
#endif
#ifndef DOTR_TEST_BGM_ID
#define DOTR_TEST_BGM_ID 2
#endif
extern int printf(const char *,...);
extern void thd_pass(void);
_Alignas(32) u8 dotr_sd_work[0x2a80+32];
s32 *g_SDValue,g_SDBuffer;
static unsigned init,n,commands[32],cases,failures;
static unsigned status_polls;
static unsigned char range[2052];
static void check(int ok) { ++cases; if(!ok) { ++failures; printf("DOTR sound check %u failed\n",cases); } }
s32 dotr_sound_device_init(void) { ++init;return 1; }
s32 SDRPC_SendCommand(s32 op,...) {
    if(op==0x5002) { ++status_polls; return 1; } /* no PS2 device snapshot */
    if(n<32) commands[n]=op; ++n; return 1;
}
/* No sample-bank DMA is part of this guest. Fail on any attempted use. */
s32 SDRPC_StartTransferToIop(s32 src,s32 dst,s32 bytes) { ++failures;return -1; }
s32 SDRPC_TranserToIopStatus(void) { ++failures;return -1; }
int main(void) {
    u32 h=2166136261u;
    SzMem_Init();dotr_game_start_environment();SzFile_Init();check(RhFile_Init());
    char saved=s_szReadPCMListAtFirst[4];
    s_szReadPCMListAtFirst[4]='x'; SzSound_Init();
#ifdef DOTR_DC_ADX_BGM
    check(SzSound_IsStandby() && init==1 && n==16 && !SDFS_IsUsingNow());
    check(commands[0]==0xf005 && commands[14]==0x5f12 && commands[15]==0xf003);
    s_szReadPCMListAtFirst[4]=saved;
    static u8 reference[4096]; /* Disc-range fixture only, never installed in SD work. */
    check(SDFS_ReadToEEBlock((s32)s_szReadPCMListAtFirst,(s32)reference,0,sizeof reference));
    const u8 *table=reference;
    check(!g_SDValue[0x85] && !g_SDValue[0x86] && !g_SDValue[0x87]);
#else
    check(!SzSound_IsStandby() && !init && !n && !SDFS_IsUsingNow());
    s_szReadPCMListAtFirst[4]=saved; SzSound_Init();
    check(SzSound_IsStandby() && init==1 && n==18);
    check(commands[0]==0xf005 && commands[14]==0x5f12 && commands[15]==0x5000 &&
          commands[16]==0x5005 && commands[17]==0xf003);
    const u8 *table=(const u8 *)(g_SDValue+0x84);
    check(g_SDValue[0x85]==2 && g_SDValue[0x86]==221088 && g_SDValue[0x87]==1085088);
#endif
    for(int i=0;i<4096;i++) h=(h^table[i])*16777619u;
    check(h==TABLE_HASH);
    check(!SD_BGMPreLoad(1,1) && !SzSound_IsLoadingBGM());
#ifdef DOTR_DC_ADX_BGM
    check(snd_stream_init_ex(2,16384)==0);
#endif
    check(SzSound_PlayBGM(DOTR_TEST_BGM_ID,0) && SzSound_IsLoadingBGM() && g_SDValue[0x892]==DOTR_TEST_BGM_ID &&
          g_SDValue[0x7f]==1);
#ifdef DOTR_DC_ADX_BGM
    struct dotr_bgm_status st={0};
    unsigned began=dotr_disc_time_us();
    while(!st.ready && !st.error && dotr_disc_time_us()-began<8000000) {
        gain_tick();dotr_bgm_status(&st);
    }
    check(st.ready && !st.playing && !st.copied && !SzSound_IsLoadingBGM());
    check(SzSound_PlayBGM(DOTR_TEST_BGM_ID,1) && g_SDValue[0x7f]==2 && n==16);
    began=dotr_disc_time_us();
    while(st.copied<96000 && !st.error && dotr_disc_time_us()-began<10000000) {
        dotr_bgm_watch(g_SDValue);dotr_bgm_status(&st);thd_sleep(3);
    }
    printf("DOTR music track=%d ready=%d playing=%d rate=%u ch=%u copied=%lu cb=%lu short=%lu err=%d\n",
           st.track,st.ready,st.playing,st.rate,st.channels,(unsigned long)st.copied,
           (unsigned long)st.callbacks,(unsigned long)st.shortages,st.error);
    check(st.playing && (g_SDValue[0]&0x100) && !st.error && st.track==DOTR_TEST_BGM_ID &&
          st.rate==24000 && st.channels==2 && st.copied>=96000 && !st.shortages);
    /* Deliver explicit gain ticks, independent of the faster refill pump. */
    check(SD_BGMGetVolume()==32767 && st.source_gain==128 && st.output_volume==255);
    SD_BGMFadeOut(-256);
    for(int t=0;t<4;t++) gain_tick();
    check(SD_BGMGetVolume()==31743);
    check(dotr_bgm_request_cue(DOTR_TEST_BGM_ID,DOTR_BGM_PLAY));
    for(int t=0;t<4;t++) gain_tick();
    check(SD_BGMGetVolume()==32767);
    SD_BGMSetSourceLevel(0,0);
    for(int t=0;t<8;t++) gain_tick();
    dotr_bgm_status(&st);
    check(st.playing && !st.source_gain && !st.output_volume && SD_BGMGetVolume()==32767);
    unsigned long long muted=st.copied;
    began=dotr_disc_time_us();
    while(st.copied<muted+24576 && !st.error && dotr_disc_time_us()-began<4000000) {
        dotr_bgm_watch(g_SDValue);dotr_bgm_status(&st);thd_sleep(3);
    }
    check(st.playing && !st.shortages && st.copied>=muted+24576);
    SD_BGMSetSourceLevel(128,64);
    gain_tick();dotr_bgm_status(&st);
    check(st.source_gain==64 && st.output_volume==127);
    gain_tick();
    unsigned long long resumed=st.copied;
    began=dotr_disc_time_us();
    while(st.copied<resumed+24576 && !st.error && dotr_disc_time_us()-began<4000000) {
        dotr_bgm_watch(g_SDValue);dotr_bgm_status(&st);thd_sleep(3);
    }
    check(st.source_gain==128 && st.output_volume==255 && !st.shortages && st.copied>=resumed+24576);
    SD_BGMFadeOut(0x100);
    for(int t=0;t<127;t++) gain_tick();
    check(SD_BGMGetVolume()==255 && (g_SDValue[0]&0x100));
    gain_tick();
    dotr_bgm_status(&st);
    check(!st.raw_gain && st.stopped && !(g_SDValue[0]&0x100));
    check(status_polls>=146);
    int stop=dotr_bgm_stop_cue();
    dotr_bgm_status(&st);
    printf("DOTR music stop=%d error=%d stopped=%d flags=%lx\n",stop,st.error,
           st.stopped,(unsigned long)g_SDValue[0]);
    check(stop && !(g_SDValue[0]&0x100));
    check(st.stopped && !st.playing && !st.error);
#else
    check(n==19 && commands[18]==0x5003);
    check(SzSound_PlayBGM(2,1) && g_SDValue[0x7f]==3 && n==20 && commands[19]==0x5003);
#endif
    __builtin_memset(range,0xa5,sizeof range);
    check(SDFS_ReadToEE((s32)s_szReadPCMListAtFirst,(s32)(range+1),9,2050)==1);
    check(SDFS_IsUsingNow() && SDFS_ReadToEEBlock((s32)s_szReadPCMListAtFirst,(s32)range,0,1)==0);
    unsigned start=dotr_disc_time_us();
    while(SDFS_IsUsingNow() && dotr_disc_time_us()-start<5000000) {SzFile_DoRequest();thd_pass();}
    check(!SDFS_IsUsingNow() && !__builtin_memcmp(range+1,table+9,2050));
    check(range[0]==0xa5 && range[2051]==0xa5);
    check(!SDFS_ReadToEEBlock((s32)s_szReadPCMListAtFirst,(s32)range,4096,1) && range[0]==0xa5);
    check(SDFS_ReadToEEBlock((s32)"short.bin",(s32)(range+1),77,2) &&
          range[0]==0xa5 && range[1]==77 && range[2]==78 && range[2051]==0xa5);
    unsigned before_term=n;
    SzSound_Term();check(!SzSound_IsStandby() && n==before_term+1 && commands[before_term]==0xf004);
    check(RhFile_Term());
    printf("DOTR sound-disc %s cases=%u failures=%u hash=%08lx commands=%u\n",
           failures?"FAIL":"PASS",cases,failures,(unsigned long)h,n);
    return failures!=0;
}
