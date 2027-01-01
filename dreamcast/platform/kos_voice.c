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
#if defined(DOTR_DC_FLYCAST_STAGE_SFX) || defined(DOTR_DC_FLYCAST_MONSTER_SFX)
#include "kos_sfx_stage.h"
#endif

static struct dotr_voice voices[DOTR_SFX_PORTS];
static struct slot {
    snd_port_t port;
    snd_port_operation_t op;
    unsigned pending,ack,applied,lost,start_token;
    struct dotr_voice proposed;
#ifdef DOTR_DC_SFX_RING_WORKER
    uint32_t stage_floor, stage_frames, stage_pending_frames;
    unsigned stage, stage_committed, stage_predecessor;
    struct dotr_voice stage_previous;
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
    unsigned ring_bank, ring_previous_bank;
#endif
    int next_bank;
    unsigned next_normal, next_new_loan;
    snd_channel_config_t next_config;
#endif
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    uint32_t pending_address,pending_format,pending_frames;
    uint32_t format,frames;
    unsigned bank,stopped,new_loan;
#endif
#if defined(DOTR_DC_SFX_RING_WORKER) || defined(DOTR_DC_FLYCAST_BANK_REUSE)
    uint32_t address,session,command_token;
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
#if defined(DOTR_DC_SFX_RING_WORKER) || defined(DOTR_DC_FLYCAST_BANK_REUSE)
        s->command_token=s->op.token;
#endif
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
        s->stopped=s->pending==SND_OBSERVATION_STOP;
#endif
        if(s->pending==SND_OBSERVATION_START) {
            s->start_token=s->op.token;
#if defined(DOTR_DC_SFX_RING_WORKER) || defined(DOTR_DC_FLYCAST_BANK_REUSE)
            s->session=s->op.session;
#endif
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
            s->address=s->pending_address;
            s->format=s->pending_format;
            s->frames=s->pending_frames;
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

#ifdef DOTR_DC_SFX_RING_WORKER
/* Only the game thread performs the handoff. No normal observation or
 * command accesses this port until the worker has joined it. */
static int stage_sync(unsigned i) {
    struct slot *s=&hw[i];
    struct dotr_stage_receipt r;
    int state=dotr_stage_inspect(i,&r);
    if(state==DOTR_STAGE_PENDING) return 1;
    if(state<0) return 0;
    if((state!=DOTR_STAGE_PLAYING && state!=DOTR_STAGE_RETURNED) ||
       r.port!=s->port || (s->session && r.session!=s->session)) goto stale;
    if(r.rejected) {
        if(r.start_token!=s->stage_floor) goto stale;
        if(!s->stage_predecessor) {
            /* The worker never applied the stage START. The checked old
             * ordinary generation (or a virgin port) belongs to the game. */
            if(state!=DOTR_STAGE_RETURNED || s->stage_committed ||
               r.command_token!=s->command_token || r.frames || r.address ||
               r.session!=s->session) goto stale;
            voices[i]=s->stage_previous;
            s->stage=0;
            return 1;
        }
        if(r.address!=s->address ||
           (s->stage_committed && s->start_token!=s->stage_floor)) goto stale;
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
        if(!s->stage_committed) s->ring_bank=s->ring_previous_bank;
#endif
    } else if(r.start_token<=s->stage_floor ||
              (s->stage_committed && (r.start_token!=s->start_token ||
                                      r.address!=s->address))) goto stale;
    unsigned frames=r.rejected ? s->stage_frames : s->stage_pending_frames;
    if(!r.session || !r.address || !frames || r.frames!=frames ||
       (state==DOTR_STAGE_PLAYING && r.command_token!=r.start_token) ||
       (state==DOTR_STAGE_RETURNED && r.command_token<=r.start_token)) goto stale;
    if(r.rejected && !s->stage_committed && !s->next_normal)
        voices[i]=s->stage_previous;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    if(!s->stage_committed && !r.rejected) {
        /* This owner observed the same physical voice fetch from its
         * independent stage ring. Preserve any prospectively queued
         * ordinary bank loan until its own START settles. */
        for(unsigned bank=0;bank<4;bank++)
            if(!s->next_normal || bank!=(unsigned)s->next_bank)
                borrowers[bank]&=~(1u<<i);
        s->next_new_loan=1;
    }
    s->format=SND_CHANNEL_SAMPLE_PCM16;
    s->frames=r.frames;
    s->bank=4;
    s->stopped=state==DOTR_STAGE_RETURNED;
#endif
    s->address=r.address;
    s->session=r.session;
    s->command_token=r.command_token;
    s->start_token=r.start_token;
    s->stage_frames=r.frames;
    s->stage_committed=1;
    if(state==DOTR_STAGE_RETURNED) {
        s->stage=0;
        voices[i]=(struct dotr_voice){0};
    }
    return 1;
stale:
    errno=ESTALE;
    return 0;
}
#endif

static int post_normal(unsigned i,int bank,const snd_channel_config_t *config) {
    struct slot *s=&hw[i];
    if(snd_port_playback_start(s->port,config,0,&s->op)!=1) return 0;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    dotr_sfx_device_lend_managed(bank);
    s->new_loan=!(borrowers[bank]&(1u<<i));
    borrowers[bank]|=1u<<i;
    s->pending_address=config->sample_address;
    s->pending_format=config->format;
    s->pending_frames=config->sample_count;
#else
    (void)bank;
#endif
    s->pending=SND_OBSERVATION_START;
    return 1;
}

/* A single-copy, ungrouped one-shot can restart on its own managed
 * port even if it just reached key-off. KOS checks the active port in
 * START. No other voices, pending transitions or ARAM loans may be
 * inferred from this shortcut. */
static int repeat_port(unsigned bank,unsigned cue,unsigned second,int once,
                       const struct dotr_device_sample *sample) {
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    if(!once && cue==second && !group_stops && sample->policy[3]==0x10 &&
       sample->loop_start==UINT32_MAX && sample->frames<=65534) {
        int target=-1;
        for(unsigned i=0;i<DOTR_SFX_PORTS;i++) {
            const struct slot *s=&hw[i];
            if(s->pending || s->lost) return -1;
#ifdef DOTR_DC_SFX_RING_WORKER
            if(s->stage || s->next_normal) return -1;
#endif
            /* Limit one and no exclusion group means a unique match
             * outranks every idle or weaker port. Leave unrelated voices
             * occupied until a selection actually needs their state. */
            if(!voices[i].used || voices[i].bank!=bank || voices[i].cue!=cue)
                continue;
            if(target>=0 || !s->start_token || s->stopped || s->address!=sample->address ||
               s->bank!=bank || s->frames!=sample->frames || s->format!=SND_CHANNEL_SAMPLE_ADPCM)
                return -1;
            target=i;
        }
        return target;
    }
#else
    (void)bank; (void)cue; (void)second; (void)once; (void)sample;
#endif
    return -1;
}

/* A late SAMPLE on an already settled voice is distinct from an
 * uncertain START/STOP. Leave that voice occupied until it qualifies. */
static int refresh_voices(uint32_t *late, int selecting) {
    int ok=1;
    *late=0;
    for(unsigned i=0;i<DOTR_SFX_PORTS;i++) {
#ifdef DOTR_DC_SFX_RING_WORKER
        struct slot *slot=&hw[i];
        if(slot->stage && !stage_sync(i)) { ok=0; continue; }
        if(slot->stage) continue;
        if(slot->next_normal) {
            if(!post_normal(i,slot->next_bank,&slot->next_config)) { ok=0; continue; }
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
            slot->new_loan=slot->next_new_loan;
#endif
            slot->next_normal=0;
        }
#endif
        if(!settle(i)) { ok=0; continue; }
        /* SAMPLE waits on the audio CPU. A watch tick must still settle
         * commands and service ring transitions, but a finished one-shot
         * can stay occupied until the next selection. No sample loans
         * are released here. Keep group stops on the checked path. */
        if(!voices[i].used || (!selecting && !group_stops)) continue;
        snd_port_playback_state_t s;
        if(snd_port_playback_get_state(hw[i].port,100,&s)<0) {
            if(errno==ETIMEDOUT) *late|=UINT32_C(1)<<i;
            else ok=0;
            continue;
        }
        if(s.state!=SND_PLAYBACK_ACTIVE || s.start_token!=hw[i].start_token) {
            ok=0;
            continue;
        }
        /* A fresh owned key-off makes a logical port available, not its ARAM. */
        if(!s.key_on) voices[i].used=0;
    }
    dotr_voice_tick(voices);
    return ok;
}

int dotr_sfx_watch(void) {
    uint32_t late;
    return refresh_voices(&late,0) && !late && stop_mask(group_stops);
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
#ifdef DOTR_DC_SFX_RING_WORKER
        /* Cancel only the unposted ordinary successor. Its prospective
         * bank loan is kept until the ordinary bank retirement sweep. */
        s->next_normal=0;
        if(s->stage) {
            if(dotr_stage_stop(i)<0 || !stage_sync(i) || s->stage) {
                if(!errno) errno=EBUSY;
                ok=0;
                continue;
            }
        }
#endif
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
#ifdef DOTR_DC_SFX_RING_WORKER
        if(slot->stage || slot->next_normal) { errno=EBUSY; return -1; }
#endif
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
#ifdef DOTR_DC_SFX_RING_WORKER
        if(voice->stage && !stage_sync(i)) return 0;
        if(voice->next_normal && voice->next_bank==(int)bank) { errno=EBUSY; return 0; }
        /* A qualified stage START may have retired this old bank loan. */
        if(!(borrowers[bank]&(1u<<i))) continue;
        if(voice->stage) { errno=EBUSY; return 0; }
#endif
        if(!settle(i) || !voice->start_token) return 0;
        if(voice->bank!=bank) {
            uint32_t sample_bytes=voice->frames/2;
#ifdef DOTR_DC_SFX_RING_WORKER
            if(voice->format==SND_CHANNEL_SAMPLE_PCM16) sample_bytes=voice->frames*2;
#endif
            uint32_t end=voice->address+sample_bytes;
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

#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
int dotr_sfx_retire_monster(unsigned bank) {
    int retired=1;
    for(unsigned i=0;i<DOTR_SFX_PORTS;i++) {
        struct slot *s=&hw[i];
        if(!s->stage || (s->ring_bank!=bank &&
           (s->stage_committed || !s->stage_predecessor || s->ring_previous_bank!=bank)))
            continue;
        if(!stage_sync(i)) {
            retired=0;
            continue;
        }
        if(!s->stage) continue;
        if(s->ring_bank==bank) {
            /* The successor on an unrelated bank, if any, remains queued. */
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
            dotr_stage_retire_pool(i,bank);
#else
            dotr_stage_stop(i);
#endif
            retired=0;
        } else if(!s->stage_committed && s->stage_predecessor &&
                  s->ring_previous_bank==bank) {
            retired=0;
        }
    }
    return retired;
}
#endif

int dotr_sfx_play(unsigned bank,unsigned cue,unsigned second,unsigned volume,
                  unsigned pan,unsigned send,int once,int mono) {
    struct dotr_device_sample a;
    int group;
    uint32_t late;
    const int valid=!send && volume<=255 && pan<=127 &&
        dotr_sfx_device_pair(bank,cue,second,&group,&a);
    const int repeat=valid ? repeat_port(bank,cue,second,once,&a) : -1;
    if(!refresh_voices(&late,repeat<0) || (!late && !stop_mask(group_stops)) ||
       !valid) return 0;
    struct dotr_voice_plan plan=dotr_voice_choose(voices,bank,cue,a.policy,once);
    if(plan.target<0) return 0;
    if(late) {
        /* Admit only an independent request into an idle voice. Keep the
         * exact authored repeat and exclusion decisions for affected voices. */
        if(voices[plan.target].used || group_stops || (a.policy[3]&15)) return 0;
        for(unsigned i=0;i<DOTR_SFX_PORTS;i++) {
            if((late&(UINT32_C(1)<<i)) && voices[i].bank==bank && voices[i].cue==cue)
                return 0;
        }
    }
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
    c.sample_rate=dotr_voice_hz(a.policy[5],a.policy[4]&127);
    unsigned level=((unsigned)a.policy[0]<<7)|255u;
    if(volume) level=level*(volume&127)/128;
    if(level>16383) level=16383;
    c.volume=(level*255+8191)/16383;
    c.pan=(!volume || mono)?128:pan<64?pan*2:128+(pan-64)*127/63;
    unsigned i=plan.target;
    struct slot *s=&hw[i];
#ifdef DOTR_DC_SFX_RING_WORKER
    if(s->next_normal) { errno=EAGAIN; return 0; }
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    unsigned ring_frames;
    const bool system_cue=bank==0 && group==0 && cue>=0x22 && cue<=0x25 &&
        (second==cue || ((cue==0x22 || cue==0x24) && second==cue+1 && !volume && !once));
    const bool monster_cue=bank>=2 && second==cue;
    const bool card_cue=bank==1 && group==0 && cue==DOTR_CARD_LONG_CUE && second==cue;
    if((system_cue || monster_cue || card_cue) && !c.loop_enabled && a.frames>65534) {
#elif defined(DOTR_DC_FLYCAST_MONSTER_SFX)
    unsigned ring_frames=0;
    if(bank>=2 && second==cue && !volume && a.loop_start==UINT32_MAX) {
        int member=dotr_sfx_device_monster_source(bank,group);
        if(member==35 && (cue==3 || cue==6) && a.policy[3]==0x10 &&
           a.frames==(cue==3 ? 142660u : 70952u) && c.sample_rate==11016)
            ring_frames=8192;
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
        if(member==168 && cue==10 && a.policy[3]==0x20 && a.frames==78036 &&
           c.sample_rate==34980) ring_frames=16384;
#endif
    }
    if(ring_frames) {
#else
    unsigned ring_frames=8192;
    if(bank==0 && group==0 && (cue==0x22 || cue==0x24) && second==cue+1 &&
       !volume && !once && a.loop_start==UINT32_MAX && a.policy[3]==0x20 &&
       a.frames==(cue==0x22 ? 87920u : 87640u) && c.sample_rate==11016) {
#endif
        if(s->stage && !s->stage_committed) { errno=EAGAIN; return 0; }
        if(!acquire(s)) return 0;
        struct dotr_stage_receipt predecessor={.port=s->port,.session=s->session,
            .start_token=s->start_token,.command_token=s->command_token,
            .address=s->stage?s->address:0,.frames=s->stage?s->stage_frames:0};
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        if(dotr_stage_submit_pool(i,bank,group,cue,&c,s->ring_bank,&predecessor,&ring_frames)<0)
            return 0;
#else
        if(dotr_stage_submit(i,cue,&predecessor)<0) return 0;
#endif
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
        s->ring_previous_bank=s->ring_bank;
        s->ring_bank=bank;
#endif
        s->stage_predecessor=s->stage;
        s->stage_previous=voices[i];
        s->stage=1;
        s->stage_committed=0;
        s->stage_floor=s->start_token;
        s->stage_pending_frames=ring_frames;
        dotr_voice_started(&voices[i],bank,cue,a.policy);
        return stop_mask(plan.stop_others);
    }
#endif
    if(snd_channel_config_validate(&c)<0) return 0; /* never truncate a long cue */
    if(!acquire(s)) return 0;
#ifndef DOTR_DC_FLYCAST_BANK_REUSE
    if(!dotr_sfx_device_sample(bank,group,cue,&a)) return 0;
#endif
#ifdef DOTR_DC_SFX_RING_WORKER
    if(s->stage) {
        if(dotr_stage_stop(i)<0) return 0;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
        dotr_sfx_device_lend_managed(bank);
        s->next_new_loan=!(borrowers[bank]&(1u<<i));
        borrowers[bank]|=1u<<i;
#endif
        s->next_bank=bank;
        s->next_config=c;
        s->next_normal=1;
        dotr_voice_started(&s->proposed,bank,cue,a.policy);
        voices[i]=s->proposed;
        proposed_stops[i]=plan.stop_others;
        return 1;
    }
#endif
    if(!post_normal(i,bank,&c)) return 0;
    dotr_voice_started(&s->proposed,bank,cue,a.policy);
    proposed_stops[i]=plan.stop_others;
    /* The bank loan and START receipt are already owned. Let independent
     * one-shots start while the game draws. The next watch, selection,
     * STOP or bank retirement settles the receipt before using the port.
     * Group transitions still wait here before stopping their siblings. */
    if(!c.loop_enabled && !(a.policy[3]&15) && !plan.stop_others && !group_stops)
        return 1;
    return settle(i) && stop_mask(group_stops);
}
