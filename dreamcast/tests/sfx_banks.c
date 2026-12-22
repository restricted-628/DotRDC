/* Private authored banks on /cd. This exercises the disc owner and one real
 * AICA START, not yet the game's allocator, cue pitch, or audible parity. */
#include <kos.h>
#include <dc/sound/sfxmgr.h>
#include "dreamcast/sfx_bank.h"
extern int dotr_sound_device_init(void);
static unsigned cases, failures;
static void check(int v) { ++cases; if(!v) {++failures; printf("DOTR bank check %u failed\n",cases);} }

static int load(struct dotr_sfx_read *r,unsigned slot,unsigned member) {
    if(!dotr_sfx_read_begin(r,slot,member)) return 0;
    check(!dotr_sfx_read_drop(r) && !dotr_sfx_read_begin(r,slot,member));
    int s;
    while((s=dotr_sfx_read_poll(r))==0) thd_pass();
    return s==1;
}

int main(void) {
    struct dotr_sfx_read system={0},card={0},monster={0},other={0};
    struct dotr_sfx_cue c,d;
    check(!dotr_sfx_read_begin(&system,4,0) && !dotr_sfx_read_begin(&system,0,1));
    if(!load(&system,0,0) || !load(&card,1,0) || !load(&monster,2,13) || !load(&other,3,505)) {
        check(0); goto done;
    }
    check(system.bank.cues==41 && system.bank.samples==32 && card.bank.cues==88 && card.bank.samples==87);
    check(dotr_sfx_bank_cue(&system.bank,30,&c) && c.loop_start==4200 && c.frames==39564);
    check(dotr_sfx_bank_cue(&other.bank,2,&c) && !c.loop_start && c.frames==2996);
    check(dotr_sfx_bank_cue(&system.bank,34,&c) && dotr_sfx_bank_cue(&system.bank,35,&d) &&
          c.frames==87920 && d.frames==87920 && c.adpcm!=d.adpcm);
    check(dotr_sfx_bank_cue(&card.bank,87,&c) && c.frames==75320 && c.loop_start==UINT32_MAX);
    check(dotr_sfx_bank_cue(&monster.bank,6,&c) && c.frames==(73728-64224+16)/16*28);
    check(!dotr_sfx_bank_cue(&system.bank,41,&c) && !dotr_sfx_read_begin(&system,0,0));
    if(dotr_sfx_bank_cue(&system.bank,0,&c) && c.frames==1232 && dotr_sound_device_init()) {
        sfxhnd_t h=snd_sfx_load_raw_buf((char *)c.adpcm,c.bytes,44100,4,1);
        check(h!=SFXHND_INVALID && snd_sfx_play(h,200,128)>=0);
        /* Fixed test pitch. Don't unload played ARAM on an assumed end. */
        thd_sleep(100);
    } else check(0);
    check(dotr_sfx_read_drop(&system) && dotr_sfx_read_drop(&card) &&
          dotr_sfx_read_drop(&monster) && dotr_sfx_read_drop(&other));
    check(dotr_sfx_read_poll(&system)<0 && load(&system,2,35));
    check(dotr_sfx_bank_cue(&system.bank,3,&c) && c.frames==142660 && dotr_sfx_read_drop(&system));
done:
    printf("DOTR sfx-banks %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
    return failures!=0;
}
