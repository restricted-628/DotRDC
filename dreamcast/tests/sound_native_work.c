/* Real game sound lifecycle and queues. Controlled file, bank, voice and
 * music services; no SIF DMA submit/status or IOP RPC symbol is supplied. */
#include "common.h"
#include <stddef.h>
#include "dreamcast/sfx_device.h"
#include "dreamcast/bgm.h"
#include "dreamcast/sound_transition.h"
s32 *g_SDValue,g_SDBuffer;
_Alignas(32) u8 dotr_sd_work[0x2a80+32];
static volatile unsigned cases,failures;
static int device_ok,init_calls,bgm_stop_ok,clear_ok,clear_calls;
static int file_calls,voice_ticks,bgm_ticks,bgm_polls,levels,resumes;
static int probes,has_env,errors,unexpected;
static void check(int ok) { ++cases; failures+=!ok; }
#undef func_00198948
void *func_00198948(void *dst,int c,unsigned bytes) { return __builtin_memset(dst,c,bytes); }
unsigned char *dotr_disc_env(const char *k) {
    (void)k; ++unexpected; return NULL;
}
int snd_stream_init_ex(int channels, size_t bytes) {
    ++init_calls; unexpected+=channels!=2 || bytes!=16384; return device_ok?0:-1;
}
s32 SDFS_ReadToEEBlock(s32 f,s32 dst,s32 off,s32 len) {
    ++file_calls;
    unexpected+=!f || dst!=(s32)(g_SDValue+0x84) || off || len!=4096;
    return 0;
}
s32 SDFS_ReadToEE(s32 f,s32 dst,s32 off,s32 len) { ++unexpected;return -1; }
s32 SDFS_IsUsingNow(void) { return 0; }
void dotr_bgm_source_level(int a,int b) { levels++; unexpected+=a!=128 || b!=128; }
void dotr_bgm_suspend(int a) { resumes++; unexpected+=a!=0; }
void dotr_bgm_vblank(int *w) { ++bgm_ticks; w[0x7b]=23000; }
void dotr_bgm_watch(int *w) { ++bgm_polls; unexpected+=w!=g_SDValue; dotr_bgm_vblank(w); }
int dotr_bgm_has_cue(int id) { return id==2; }
static int last_fade;
void dotr_bgm_fade(int step,int up) { last_fade=up ? step : -step; }
int dotr_bgm_stop(void) { return bgm_stop_ok?0:-1; }
int dotr_sfx_watch(void) { ++voice_ticks; return 1; }
int dotr_sfx_device_clear(void) { ++clear_calls; return clear_ok; }
int dotr_sfx_device_begin(unsigned slot,int group,unsigned member) { ++unexpected;return 0; }
static int boot_begin,boot_poll,boot_wait;
int dotr_sfx_device_begin_boot(void) { return boot_begin; }
int dotr_sfx_device_poll(void) { return boot_wait ? boot_poll : 0; }
void thd_sleep(unsigned ms) { unexpected+=ms!=1; ++boot_wait; }
s32 SzDuel_Xax2New(s32 n) { ++unexpected;return n; }
s32 RhFile_ExistFile(s32 name) {
    ++probes; unexpected+=__builtin_strcmp((char *)name,"env00023.env")!=0;
    return has_env;
}
int printf(const char *fmt,...) {
    __builtin_va_list ap;
    __builtin_va_start(ap,fmt);
    unexpected+=__builtin_strcmp(fmt,"DotR: unsupported ambience asset %s\n")!=0
             || __builtin_strcmp(__builtin_va_arg(ap,char *),"env00023.env")!=0;
    __builtin_va_end(ap);
    ++errors; return 0;
}
__attribute__((noinline)) int dotr_native_result(void) { return failures!=0; }
int main(void) {
    SzSound_Init(); check(!SzSound_IsStandby() && init_calls==1 && file_calls==0);
    SzSound_Init(); check(!SzSound_IsStandby() && init_calls==2 && !resumes);
    boot_begin=boot_poll=1;
    check(!dotr_sound_boot_bank() && !boot_wait);
    device_ok=1; SzSound_Init();
    boot_begin=0;
    check(!dotr_sound_boot_bank() && !boot_wait);
    boot_begin=1; boot_poll=-1;
    check(!dotr_sound_boot_bank() && boot_wait==1);
    boot_wait=0; boot_poll=1;
    check(dotr_sound_boot_bank() && boot_wait==1);
    check(SzSound_IsStandby() && init_calls==3 && !file_calls && resumes==1 && levels==1);
    check(g_SDValue[0]==0xf1 && g_SDValue[1]==14 && !g_SDValue[5] && g_SDValue[0x7a]==-1);
    SzSound_Init(); check(!file_calls && init_calls==3);
    check(!SzSound_PlayBGM(1,0) && !SzSound_PlayBGM(1,1) && !SzSound_IsLoadingBGM());
    check(SzSound_PlayBGM(2,0) && g_SDValue[0x892]==2 && SzSound_IsLoadingBGM());
    check(!SzSound_PlayBGM(1,1) && g_SDValue[0x892]==2 && g_SDValue[0x7f]==1);
    check(SzSound_PlayBGM(0x23a7,1) && g_SDValue[0x892]==0x23a7);
    /* A held KOSdec stream must not rebind or publish before checked START. */
    g_SDValue[0]&=~0x2000;
    g_SDValue[0x77]=2; g_SDValue[0x7f]=4; g_SDValue[0x79]=0;
    last_fade=0;
    check(SzSound_PlayBGM(2,1) && g_SDValue[0x7f]==2 && !last_fade &&
          !(g_SDValue[0]&0x100) && !g_SDValue[0x79]);
    g_SDValue[0]|=0x300; g_SDValue[0x7b]=32767; g_SDValue[0x895]=2;
    check(SzSound_PlayBGM(0x23a7,1) && last_fade==-256 && g_SDValue[0x79]==100);
    check(SzSound_PlayBGM(2,1) && last_fade==256 && !SzSound_IsLoadingBGM() &&
          !g_SDValue[0x7f] && !g_SDValue[0x79] && (g_SDValue[0]&0x100));
    check(SzSound_PlayBGM(2,0) && SzSound_IsLoadingBGM() && g_SDValue[0x7f]==1);
    SD_BGMStop();
    check((g_SDValue[0]&0x2300)==0x2300 && g_SDValue[0x79]==100 &&
          g_SDValue[0x7f]==1 && g_SDValue[0x895]==2);
    bgm_stop_ok=1; SD_BGMStop(); bgm_stop_ok=0;
    check(!(g_SDValue[0]&0x2300) && !g_SDValue[0x79] &&
          !g_SDValue[0x7f] && g_SDValue[0x895]==-1);
    g_SDValue[0x2208/4]=1; g_SDValue[0x2218/4]=23;
    SzSound_VSync();
    check(voice_ticks==1 && bgm_ticks==1 && bgm_polls==1 && g_SDValue[0x7b]==23000);
    check(probes==1 && !errors && !g_SDValue[0x2208/4] && !SD_DoesExistAnySIFReq());
    has_env=1; g_SDValue[0x2208/4]=1; SzSound_VSync();
    check(probes==2 && errors==1 && !g_SDValue[0x2208/4] && !SD_DoesExistAnyCDReq());
    g_SDValue[0x2208/4]=1; g_SDValue[0x204c/4]=1;
    SzSound_VSync();
    check(g_SDValue[0x2208/4]==1 && probes==2);
    g_SDValue[0x204c/4]=0; g_SDValue[0x2218/4]=-1;
    SzSound_VSync();
    check(!g_SDValue[0x2208/4] && probes==2 && errors==1);
    SzSound_Term(); check(SzSound_IsStandby() && !clear_calls);
    bgm_stop_ok=1; SzSound_Term(); check(SzSound_IsStandby() && clear_calls==1);
    clear_ok=1; SzSound_Term(); check(!SzSound_IsStandby() && clear_calls==2);
    SzSound_VSync(); check(voice_ticks==4 && bgm_polls==4);
    check(!unexpected);
    return dotr_native_result();
}
