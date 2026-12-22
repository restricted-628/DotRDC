/* Exercise the real game wrappers, bank transfer, and firmware voice status.
 * Use the production workspace; seed only the game-ready flags for this
 * standalone probe (it is not the full title startup). */
#include <kos.h>
#include <dc/sound/sound.h>
#include "dreamcast/sfx_device.h"
extern unsigned char dotr_sd_work[],soundState[];
int *g_SDValue;
int g_SDBuffer;
extern int dotr_sound_device_init(void),SzSound_TransferSEGrp(int,int,int),SzSound_PlaySE(int,int);
extern int SzSound_StereoPlaySE(int,int,int),SzSound_StopSE(int,int);
extern void dotr_sfx_service_groups(void),SD_SEStopAll(void);
static int n,bad;
static void check(int b) { n++; if(!b) printf("DOTR voice check %d failed\n",n),bad++; }
static int playing(unsigned frames,snd_channel_status_ex_t *result) {
    int count=0;
    for(unsigned i=0;i<64;i++) {
        snd_channel_status_ex_t s;
        if(!snd_channel_get_status_ex(i,&s) && s.configured && s.playing && s.config.sample_count==frames) {
            ++count; *result=s;
        }
    }
    return count;
}
int main(void) {
    g_SDValue=(void *)dotr_sd_work; g_SDBuffer=(int)(dotr_sd_work+0x2a80);
    check(dotr_sound_device_init());
    g_SDValue[0]=0x81;g_SDValue[1]=4;
    memset(soundState,255,8);soundState[8]=1;
    check(SzSound_TransferSEGrp(0,0,0)); dotr_sfx_service_groups();
    uint64_t until=timer_ms_gettime64()+5000;
    while((g_SDValue[0]&0x4000) && timer_ms_gettime64()<until) {
        thd_sleep(1);dotr_sfx_service_groups();
    }
    check(dotr_sfx_device_ready(0,0));
    snd_channel_status_ex_t s={0};
    check(SzSound_PlaySE(0,1)); thd_sleep(20);
    int count=playing(14028,&s);
    printf("DOTR voice cue1 count=%d rate=%lu volume=%u pan=%u pos=%u\n",count,(unsigned long)s.config.sample_rate,s.config.volume,s.config.pan,s.position);
    check(count==1 && s.position && s.config.pan==128 && s.config.volume==203);
    check(s.config.sample_rate==11367);
    check(SzSound_PlaySE(0,0x8001)); thd_sleep(10); check(playing(14028,&s)==1);
    SD_SEStopAll();thd_sleep(10);check(playing(14028,&s)==1);
    check(SzSound_StopSE(0,1)); thd_sleep(10);check(!playing(14028,&s));
    check(SzSound_StereoPlaySE(0,20,255));thd_sleep(10);check(!playing(26264,&s));
    check(SzSound_StereoPlaySE(0,20,21));thd_sleep(20);
    check(playing(26264,&s)==1 && !playing(14476,&s));
    SD_SEStopAll();thd_sleep(10);check(!playing(26264,&s));
    check(SzSound_PlaySE(0,30));thd_sleep(15);
    check(playing(39564,&s)==1 && s.config.loop_enabled && s.config.loop_start==4200);
    check(SzSound_StopSE(0,-1));thd_sleep(10);check(!playing(39564,&s));
    printf("DOTR sfx-banks %s cases=%d failures=%d\n",bad?"FAIL":"PASS",n,bad);
    return !!bad;
}
