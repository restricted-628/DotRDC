/* The game owns the logical policy; KOS owns physical port reservation and
 * START/STOP attribution. All calls are made from the game thread. */
#include <dc/sound/playback.h>
#include <errno.h>
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
#include <arch/timer.h>
#include <dc/g2bus.h>
#include <kos/thread.h>
#endif
#include "dreamcast/sfx_device.h"
#include "dreamcast/sfx_voice.h"

static struct dotr_voice voices[DOTR_SFX_PORTS];
static struct slot {
    snd_port_t port;
    snd_port_operation_t op;
    unsigned pending,ack,applied,lost,start_token;
    struct dotr_voice proposed;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    uint32_t pending_address,pending_format,pending_frames;
    uint32_t address,format,frames,session,command_token;
    unsigned bank,stopped,new_loan;
#endif
} hw[DOTR_SFX_PORTS];
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
static uint32_t borrowers[4];
#endif
static uint32_t group_stops;
static uint32_t proposed_stops[DOTR_SFX_PORTS];
static int stop_mask(uint32_t mask);

static int settle(unsigned i) {
    struct slot *s=&hw[i];
    if(s->lost) return 0;
    if(!s->pending) return 1;
    if(!s->ack) {
        snd_channel_observation_t o;
        if(snd_port_playback_poll(&s->op,100,&o)<0) return 0;
        s->applied=o.result==SND_OBSERVATION_APPLIED;
        if(s->applied && (o.attribution_kind!=SND_OBSERVATION_ATTR_MANAGED ||
                          o.attribution_token!=s->op.token)) s->lost=1;
        s->ack=1;
    }
    if(snd_port_playback_consume(&s->op,100)<0) return 0;
    if(s->applied && !s->lost) {
        voices[i]=s->pending==SND_OBSERVATION_START?s->proposed:(struct dotr_voice){0};
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
        s->command_token=s->op.token;
        s->stopped=s->pending==SND_OBSERVATION_STOP;
#endif
        if(s->pending==SND_OBSERVATION_START) {
            s->start_token=s->op.token;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
            s->address=s->pending_address;
            s->format=s->pending_format;
            s->frames=s->pending_frames;
            s->session=s->op.session;
            s->bank=s->proposed.bank;
#endif
            group_stops|=proposed_stops[i];
        } else group_stops&=~(1u<<i);
    }
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    if(s->pending==SND_OBSERVATION_START && !s->applied && !s->lost && s->new_loan)
        borrowers[s->proposed.bank]&=~(1u<<i);
#endif
    s->pending=s->ack=0;
    return s->applied && !s->lost;
}

int dotr_sfx_watch(void) {
    int ok=1;
    for(unsigned i=0;i<DOTR_SFX_PORTS;i++) {
        if(!settle(i)) { ok=0; continue; }
        if(!voices[i].used) continue;
        snd_port_playback_state_t s;
        if(snd_port_playback_get_state(hw[i].port,100,&s)<0 ||
           s.state!=SND_PLAYBACK_ACTIVE || s.start_token!=hw[i].start_token) { ok=0; continue; }
        /* A fresh owned key-off makes a logical port available, not its ARAM. */
        if(!s.key_on) voices[i].used=0;
    }
    dotr_voice_tick(voices);
    return ok && stop_mask(group_stops);
}

static int acquire(struct slot *s) {
    if(s->port) return 1;
    snd_port_t p;
    if(snd_port_reserve(1,&p)<0) return 0;
    if(snd_port_playback_attach(p)<0) { snd_port_close(p); return 0; }
    s->port=p;
    return 1;
}

static int stop_mask(uint32_t mask) {
    int ok=1;
    for(unsigned i=0;i<DOTR_SFX_PORTS;i++) if(mask&(1u<<i)) {
        struct slot *s=&hw[i];
        if(!settle(i)) { ok=0; continue; }
        if(!voices[i].used) { group_stops&=~(1u<<i); continue; }
        if(snd_port_playback_stop(s->port,&s->op)<0) { ok=0; continue; }
        s->pending=SND_OBSERVATION_STOP;
        if(!settle(i)) ok=0;
    }
    return ok;
}

static int settle_all(void) {
    /* Resolve admitted operations before selecting identities for STOP. */
    for(unsigned i=0;i<DOTR_SFX_PORTS;i++) if(!settle(i)) return 0;
    return 1;
}

int dotr_sfx_stop(int bank,int cue) {
    return settle_all() && stop_mask(dotr_voice_stop_mask(voices,bank,cue));
}

int dotr_sfx_quiesce(void) {
    errno = 0;
    /* Movie ownership includes the system cues exempt from gameplay STOP ALL. */
    const uint32_t all=(UINT32_C(1)<<DOTR_SFX_PORTS)-1;
    if(!settle_all() || !stop_mask(all)) {
        if(!errno) errno=EBUSY;
        return -1;
    }
    for(unsigned i=0;i<DOTR_SFX_PORTS;i++) {
        const struct slot *slot=&hw[i];
        if(!slot->start_token) continue;
        snd_port_playback_state_t state;
        if(snd_port_playback_get_state(slot->port,100,&state)<0) return -1;
        if(state.port!=slot->port || state.start_token!=slot->start_token ||
           (state.state!=SND_PLAYBACK_ACTIVE && state.state!=SND_PLAYBACK_STOPPED)) {
            errno=ESTALE;
            return -1;
        }
        if(state.key_on) {
            errno=EBUSY;
            return -1;
        }
    }
    return 0;
}

#ifdef DOTR_DC_FLYCAST_BANK_REUSE
/* The pinned Flycast mixer advances unprescaled Timer B once per sample.
 * RR=31 takes at most 159 ticks to disable; a full unseen timer traversal
 * only reduces the credit below. There is no hardware retirement claim. */
#define FLYCAST_TIMER_B UINT32_C(0xa0702894)
#define FLYCAST_RELEASE_TICKS 160u

static int checked_bank_voice(const struct slot *voice,int terminal) {
    snd_port_info_t port;
    snd_port_playback_state_t state;
    if(!voice->start_token || snd_port_query(voice->port,&port)<0 ||
       port.channel_count!=1 || (unsigned)port.channels[0]>=64 ||
       snd_port_playback_get_state(voice->port,100,&state)<0) return 0;
    if(state.port!=voice->port || state.session!=voice->session ||
       state.channel!=(unsigned)port.channels[0] ||
       state.start_token!=voice->start_token || state.command_token!=voice->command_token ||
       state.state!=(voice->stopped?SND_PLAYBACK_STOPPED:SND_PLAYBACK_ACTIVE) ||
       (voice->stopped && state.key_on) || (terminal && state.position)) return 0;

    uintptr_t reg=UINT32_C(0xa0700000)+state.channel*0x80u;
    uint32_t control=g2_read_32(reg);
    uint32_t address=((control&0x7fu)<<16)|(g2_read_32(reg+4)&0xffffu);
    return address==voice->address && ((control>>7)&3u)==voice->format &&
           (g2_read_32(reg+0xc)&0xffffu)==voice->frames &&
           (!voice->stopped || (!(control&0x4000u) && (g2_read_32(reg+0x14)&31u)==31u));
}

static int wait_bank_release(void) {
    uint64_t until=timer_ms_gettime64()+100;
    uint32_t previous=g2_read_32(FLYCAST_TIMER_B),elapsed=0;
    while(timer_ms_gettime64()<until) {
        uint32_t now=g2_read_32(FLYCAST_TIMER_B);
        if((previous|now)&0x700u) return 0;
        elapsed+=(now-previous)&0xffu;
        if(elapsed>=FLYCAST_RELEASE_TICKS) return 1;
        previous=now;
        thd_pass();
    }
    return 0;
}

int dotr_sfx_retire_bank(unsigned bank,uint32_t begin,uint32_t bytes) {
    uint32_t mask=borrowers[bank],stopped=0;
    for(unsigned i=0;i<DOTR_SFX_PORTS;i++) if(mask&(1u<<i)) {
        struct slot *voice=&hw[i];
        if(!settle(i) || !voice->start_token) return 0;
        if(voice->bank!=bank) {
            uint32_t end=voice->address+voice->frames/2;
            /* A known successor has fetched from its own sample range.
               Never stop an unrelated voice to retire an old loan. */
            if((voice->address<begin+bytes && end>begin) ||
               !checked_bank_voice(voice,0)) return 0;
            continue;
        }
        if(!voice->stopped) {
            if(snd_port_playback_stop(voice->port,&voice->op)<0) return 0;
            voice->pending=SND_OBSERVATION_STOP;
            if(!settle(i)) return 0;
        }
        if(!checked_bank_voice(voice,0)) return 0;
        stopped|=1u<<i;
    }
    if(stopped && !wait_bank_release()) return 0;
    for(unsigned i=0;i<DOTR_SFX_PORTS;i++)
        if((stopped&(1u<<i)) && !checked_bank_voice(&hw[i],1)) return 0;
    borrowers[bank]=0;
    return 1;
}
#endif

int dotr_sfx_play(unsigned bank,unsigned cue,unsigned second,unsigned volume,
                  unsigned pan,unsigned send,int once,int mono) {
    struct dotr_device_sample a;
    int group;
    if(!dotr_sfx_watch() || send || volume>255 || pan>127 ||
       !dotr_sfx_device_pair(bank,cue,second,&group,&a)) return 0;
    struct dotr_voice_plan plan=dotr_voice_choose(voices,bank,cue,a.policy,once);
    if(plan.target<0) return 0;
    snd_channel_config_t c;
    if(snd_channel_config_init(&c)<0) return 0;
    c.sample_address=a.address;
    c.sample_count=c.loop_end=a.frames;
    c.loop_enabled=a.loop_start!=UINT32_MAX;
    c.loop_start=c.loop_enabled?a.loop_start:0;
    /* A whole-sample rewind repeats the bank's authored key-on history.
       Keep continuous history for loops that enter partway through a sample. */
    c.format=c.loop_enabled && c.loop_start!=0
        ? SND_CHANNEL_SAMPLE_ADPCM_LOOP : SND_CHANNEL_SAMPLE_ADPCM;
    unsigned pitch=dotr_voice_pitch(a.policy[5],a.policy[4]&127);
    c.sample_rate=(pitch*48000u+2048u)/4096u;
    unsigned level=((unsigned)a.policy[0]<<7)|255u;
    if(volume) level=level*(volume&127)/128;
    if(level>16383) level=16383;
    c.volume=(level*255+8191)/16383;
    c.pan=(!volume || mono)?128:pan<64?pan*2:128+(pan-64)*127/63;
    if(snd_channel_config_validate(&c)<0) return 0; /* never truncate a long cue */
    unsigned i=plan.target;
    struct slot *s=&hw[i];
    if(!acquire(s)) return 0;
#ifndef DOTR_DC_FLYCAST_BANK_REUSE
    if(!dotr_sfx_device_sample(bank,group,cue,&a)) return 0;
#endif
    if(snd_port_playback_start(s->port,&c,0,&s->op)!=1) return 0;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    dotr_sfx_device_lend_managed(bank);
    s->new_loan=!(borrowers[bank]&(1u<<i));
    borrowers[bank]|=1u<<i;
    s->pending_address=c.sample_address;
    s->pending_format=c.format;
    s->pending_frames=c.sample_count;
#endif
    dotr_voice_started(&s->proposed,bank,cue,a.policy);
    proposed_stops[i]=plan.stop_others;
    s->pending=SND_OBSERVATION_START;
    return settle(i) && stop_mask(group_stops);
}
