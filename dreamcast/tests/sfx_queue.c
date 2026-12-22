/* Exercise the original game-facing enqueue and frame service. The voice
 * stop is recorded: this is a bank DMA test, not an allocator/audio test. */
#include <kos.h>
#include <dc/spu.h>
#include "dreamcast/sfx_bank.h"
#include "dreamcast/sfx_device.h"
extern int dotr_sound_device_init(void),SzSound_TransferSEGrp(int,int,int);
extern void dotr_sfx_service_groups(void);
extern unsigned char soundState[];
static int work[0x2a80/4];
int *g_SDValue=work;
static unsigned cases,failures,stops;
static void check(int b) { ++cases; if(!b) printf("DOTR queue check %u failed\n",cases),++failures; }
void SD_SEStop(int slot,int id) { ++stops;check((unsigned)slot<4 && id==-1); }
static int service(int slot,int group,int require_busy) {
    dotr_sfx_service_groups();
    if(require_busy) check((work[0]&0x4000) && !dotr_sfx_device_ready(slot,group));
    uint64_t end=timer_ms_gettime64()+7000;
    while((work[0]&0x4000) && timer_ms_gettime64()<end) {
        thd_sleep(1); dotr_sfx_service_groups();
    }
    check(!(work[0]&0x4000));
    return dotr_sfx_device_ready(slot,group);
}
int main(void) {
    check(dotr_sound_device_init()); work[0]=1; work[1]=4;
    memset(soundState,255,8);soundState[8]=1;
    check(SzSound_TransferSEGrp(0,0,0) && SzSound_TransferSEGrp(0,0,0) && stops==1);
    check(!dotr_sfx_device_ready(0,0) && service(0,0,1));
    check(SzSound_TransferSEGrp(1,0,0) && service(1,0,1));
    check(SzSound_TransferSEGrp(2,356,0) && service(2,356,1));
    check(SzSound_TransferSEGrp(3,356,0) && service(3,356,1));
    check(SzSound_TransferSEGrp(2,1,0) && service(2,1,1) && !dotr_sfx_device_ready(2,356));
    /* Member M184 is intentionally missing. Cache eviction must allow retry. */
    check(SzSound_TransferSEGrp(2,279,0) && !service(2,279,0));
    check(((int16_t *)soundState)[2]==-1 && SzSound_TransferSEGrp(2,1,0) && service(2,1,1));
    struct dotr_sfx_read ref={0};
    int ok=dotr_sfx_read_begin(&ref,0,0);
    if(ok) while(!(ok=dotr_sfx_read_poll(&ref))) thd_pass();
    struct dotr_sfx_cue cpu; struct dotr_device_sample hw;
    uint8_t block[256];
    ok=ok==1 && dotr_sfx_bank_cue(&ref.bank,34,&cpu) && dotr_sfx_device_sample(0,0,34,&hw);
    check(ok);
    if(ok) {
        check(cpu.frames==87920 && hw.frames==cpu.frames && hw.loop_start==cpu.loop_start &&
              !memcmp(hw.policy,cpu.policy,6));
        for(unsigned off=0;off<cpu.bytes;off+=sizeof block) {
            unsigned n=cpu.bytes-off; if(n>sizeof block)n=sizeof block;
            spu_memread(block,hw.address+off,n);
            if(memcmp(block,cpu.adpcm+off,n)) {ok=0;break;}
        }
        check(ok);
        check(SzSound_TransferSEGrp(0,0,1));
        dotr_sfx_service_groups();
        check(((int16_t *)soundState)[0]==-1 && !dotr_sfx_device_clear() && !dotr_sfx_device_ready(0,0));
    }
    dotr_sfx_read_drop(&ref);
    printf("DOTR sfx-banks %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
    return failures!=0;
}
