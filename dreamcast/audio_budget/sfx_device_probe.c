/* SFX-only Dreamcast guest using the real game queue, disc reader, bank
 * uploader and voice owner. The title scene is replaced with the test below. */
#include <arch/timer.h>
#include <kos/init.h>
#include <kos/thread.h>
#include <stdio.h>
#include <dc/sound/sound.h>
#include <stdlib.h>
#include "dreamcast/sfx_device.h"

KOS_INIT_FLAGS(INIT_DEFAULT);

int *g_SDValue;
int g_SDBuffer;
unsigned char soundState[12];
unsigned char D_002D0930[]="SDDIR";
char *seGroupFileNames[]={"system/system0.grp", "card/card00.grp",
                        "m%03d/m%03d.grp", "m%03d/m%03d.grp"};
extern unsigned short AlternateCardIds[];
extern void SzSound_Init(void), SzSound_VSync(void);
extern int SzDuel_Xax2New(int model);
extern int SzSound_IsStandby(void), SzSound_TransferSEGrp(int slot,int group,int force);
extern int SzSound_PlaySE(int slot,int cue), SzSound_StopSE(int slot,int cue);

static unsigned failures, checks;
static int check(int ok,const char *label) {
    ++checks;
    if(!ok) {
        ++failures;
        printf("SFX-DEVICE CHECK-FAIL %s\n",label);
    }
    return ok;
}

int SDRPC_SendCommand(int command,...) {
    check(0,"unexpected legacy IOP command");
    return command ? -1 : 0;
}

static int game_group(unsigned member) {
    for(unsigned i=0;i<0x356;i++)
        if(AlternateCardIds[i]==member && SzDuel_Xax2New((int)i)==(int)member)
            return (int)i;
    return -1;
}

static int bank_queue_idle(void) {
    const unsigned char *work=(const unsigned char *)g_SDValue;
    return !g_SDValue[0x82c] && work[0x20c4]==work[0x20c5] && !dotr_sfx_device_busy();
}

static int select_bank(int slot,int group,int force,int ready) {
    if(!check(SzSound_TransferSEGrp(slot,group,force),"game queues selection"))
        return 0;
    uint64_t until=timer_ms_gettime64()+5000;
    while(!bank_queue_idle() && timer_ms_gettime64()<until) {
        SzSound_VSync();
        thd_sleep(1);
    }
    return check(bank_queue_idle(),"bank request retired") &&
           check(dotr_sfx_device_ready((unsigned)slot,group)==ready,"published group matches request");
}

static unsigned playing(unsigned frames,snd_channel_status_ex_t *result) {
    unsigned count=0;
    for(unsigned i=0;i<64;i++) {
        snd_channel_status_ex_t status;
        if(!snd_channel_get_status_ex(i,&status) && status.configured &&
           status.playing && status.config.sample_count==frames) {
            *result=status;
            ++count;
        }
    }
    return count;
}

int main(void) {
    snd_channel_status_ex_t monster={0}, effect={0};
    uint32_t bank_address=0;
    int old_group=game_group(505), wrong_group=game_group(35);
    printf("SFX-DEVICE BEGIN\n");
    if(!check(old_group>=0 && wrong_group>=0 && old_group!=wrong_group,"actual monster remap") ||
       !check(setenv("SDDIR","/cd/SFX",1)==0,"SFX environment")) goto done;
    SzSound_Init();
    if(!check(SzSound_IsStandby() && g_SDValue[1]==4,"SFX-only startup") ||
       !select_bank(0,0,0,1)) goto done;

    printf("SFX-DEVICE ONE-SHOT cue=4 at=%lu\n",(unsigned long)timer_ms_gettime64());
    if(!check(SzSound_PlaySE(0,4),"system cue accepted")) goto done;
    thd_sleep(30);
    check(playing(4928,&effect)==1 && effect.position &&
          effect.config.sample_rate==11016 && effect.config.pan==128,
          "real system cue is advancing");
    if(!check(SzSound_StopSE(0,4),"system STOP") ||
       !select_bank(2,old_group,0,1)) goto done;

    printf("SFX-DEVICE LOOP member=505 cue=2 group=%d at=%lu\n",old_group,
           (unsigned long)timer_ms_gettime64());
    if(!check(SzSound_PlaySE(2,2),"monster cue accepted")) goto done;
    thd_sleep(30);
    if(!check(playing(2996,&monster)==1 && monster.position &&
              monster.config.loop_enabled && !monster.config.loop_start &&
              monster.config.format==SND_CHANNEL_SAMPLE_ADPCM &&
              monster.config.sample_rate==22043,"whole-sample loop START")) goto done;
    bank_address=monster.config.sample_address;
    /* Leave several complete source traversals before starting the mix. */
    thd_sleep(430);
    printf("SFX-DEVICE OVERLAP at=%lu\n",(unsigned long)timer_ms_gettime64());
    check(SzSound_PlaySE(0,4),"overlap system cue accepted");
    thd_sleep(30);
    check(playing(2996,&monster)==1 && playing(4928,&effect)==1,"loop and one-shot overlap");
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    snd_mem_status_t first, after;
    if(!check(snd_mem_get_status(&first)==0,"bank allocation baseline") ||
       !select_bank(2,wrong_group,0,1)) goto done;
    check(!dotr_sfx_device_reselect(2,old_group,505),"old generation is gone");
    printf("SFX-DEVICE REPLACEMENT at=%lu\n",(unsigned long)timer_ms_gettime64());
    check(SzSound_PlaySE(2,2),"replacement cue admitted");
    thd_sleep(100);
    check(playing(9156,&monster)==1 &&
          monster.config.sample_address==bank_address+11456,
          "M035 cue plays from the same arena");
    check(snd_mem_get_status(&after)==0 && after.allocated_blocks==first.allocated_blocks &&
          after.allocated_bytes==first.allocated_bytes,"no arena growth after B");
    if(!select_bank(2,old_group,0,1)) goto done;
    printf("SFX-DEVICE RESELECT at=%lu\n",(unsigned long)timer_ms_gettime64());
    check(SzSound_PlaySE(2,2),"A can play after reload");
    thd_sleep(100);
    check(playing(2996,&monster)==1 && monster.config.sample_address==bank_address,
          "returning M505 has its own sample in the same arena");
    check(snd_mem_get_status(&after)==0 && after.allocated_blocks==first.allocated_blocks &&
          after.allocated_bytes==first.allocated_bytes,"no arena growth after returning to A");
#else
    if(!check(SzSound_StopSE(0,4),"overlap STOP") ||
       !select_bank(2,wrong_group,0,0)) goto done;
    check(!SzSound_PlaySE(2,2),"failed swap rejects a wrong-group cue");
    if(!select_bank(2,old_group,0,1)) goto done;
    printf("SFX-DEVICE RESELECT at=%lu\n",(unsigned long)timer_ms_gettime64());
    check(SzSound_PlaySE(2,2),"retained bank accepts its own cue");
    thd_sleep(30);
    check(playing(2996,&monster)==1 && monster.config.sample_address==bank_address,
          "reselected START references the original bank");
#endif
    check(dotr_sfx_quiesce()==0,"checked voice quiesce");
    check(!dotr_sfx_device_clear(),"played bank stays owned");

done:
    printf("SFX-DEVICE %s checks=%u failures=%u\n",failures?"FAIL":"PASS",checks,failures);
    return failures!=0;
}
