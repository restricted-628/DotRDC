/* Opt-in PCM worker for the qualified Flycast mixer. The game
 * lends existing mono ports. Reserved rings and the DMA staging stay
 * with this worker for the life of the sound system. */
#include <arch/irq.h>
#include <arch/timer.h>
#include <dc/g2bus.h>
#include <errno.h>
#include <kos/sem.h>
#include <kos/thread.h>
#include "dreamcast/sfx_voice.h"
#include "kos_sfx_stage.h"

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
enum { STAGE_MAX_RING=DOTR_SFX_HIGH_RING, STAGE_RINGS=LONG_SOURCE_RINGS };
#else
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
#include "kos_sfx_ring_rate.h"
enum { STAGE_MEMBER=35, STAGE_CUE_0=3, STAGE_CUE_1=6,
       STAGE_BYTES_0=71330, STAGE_BYTES_1=35476, STAGE_POLICY=0x10 };
static uint8_t monster_adpcm_0[STAGE_BYTES_0], monster_adpcm_1[STAGE_BYTES_1];
#else
enum { STAGE_MEMBER=0, STAGE_CUE_0=0x22, STAGE_CUE_1=0x24,
       STAGE_BYTES_0=43960, STAGE_BYTES_1=43820, STAGE_POLICY=0x20 };
#endif

#ifdef DOTR_DC_FLYCAST_MONSTER_M168
enum { STAGE_HIGH_MEMBER=168, STAGE_HIGH_CUE=10, STAGE_HIGH_BYTES=39018,
       STAGE_HIGH_RATE=34980, STAGE_MAX_RING=DOTR_SFX_HIGH_RING, STAGE_SOURCES=3 };
static uint8_t monster_adpcm_high[STAGE_HIGH_BYTES];
#else
enum { STAGE_MAX_RING=8192, STAGE_SOURCES=2 };
#endif

enum {
    STAGE_RING=8192, STAGE_RATE=11016,
    STAGE_PREPARED=3, STAGE_RINGS=STAGE_SOURCES*STAGE_PREPARED, STAGE_MAX_BYTES=STAGE_BYTES_0
};
#endif
enum { STAGE_DRAIN=512, STAGE_DMA_MS=35, STAGE_RELEASE_TICKS=160 };

struct stage_decoder { uint32_t frame; int predictor, step; };
struct stage_source {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    const uint8_t *adpcm;
    struct long_source_lease lease;
    struct dotr_sfx_ring_rate rate;
    unsigned pan, replacement_sides;
#elif defined(DOTR_DC_FLYCAST_MONSTER_SFX)
    uint8_t *adpcm;
    struct dotr_sfx_ring_rate rate;
#else
    uint8_t adpcm[STAGE_MAX_BYTES];
#endif
    uint32_t frames;
    unsigned volume;
    struct stage_decoder head;
};
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
static struct stage_source stage_sources[STAGE_RINGS];
static uint32_t stage_side_aram[LONG_SOURCE_SIDES];
static unsigned stage_replacement_sides;
#else
static struct stage_source stage_sources[STAGE_SOURCES]
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
    = {{.adpcm=monster_adpcm_0}, {.adpcm=monster_adpcm_1},
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
       {.adpcm=monster_adpcm_high},
#endif
    }
#endif
;
#endif

enum stage_bank_state {
    STAGE_DIRTY, STAGE_FILLING, STAGE_READY, STAGE_LENT,
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    STAGE_PRIME_FAILED
#endif
};
static struct stage_bank {
    uint32_t base;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    unsigned frames, sample;
    uint32_t generation;
#endif
    enum stage_bank_state state; /* Game can take READY under IRQ lock. */
} stage_banks[STAGE_RINGS];

static struct stage_mailbox {
    struct dotr_stage_receipt predecessor, receipt;
    unsigned incoming; /* One-based ring index, zero means no request. */
    int status, stop, error;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    unsigned retire_side; /* Side plus one for a bank-only STOP. */
#endif
} stage_mail[DOTR_SFX_PORTS];

enum stage_phase {
    STAGE_IDLE, STAGE_START_RESULT, STAGE_ANCHOR, STAGE_RUN,
    STAGE_STOP_RESULT, STAGE_FENCE, STAGE_LOST
};
static struct stage_voice {
    enum stage_phase phase;
    unsigned ring, candidate, previous, channel;
    struct stage_decoder decode;
    struct dotr_stage_receipt current, predecessor;
    snd_port_operation_t operation;
    uint64_t before, after, origin, next_observation;
    uint32_t consumed, committed;
    int observed, rejected, error;
} stage_voices[DOTR_SFX_PORTS];

static _Alignas(32) int16_t stage_pcm[STAGE_MAX_RING];
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
static bool stage_matching_high;
#endif
static semaphore_t stage_dma_done, stage_wake;
static bool stage_worker_started;
#ifndef DOTR_DC_FLYCAST_MONSTER_POOL
static bool stage_matching_source;
#endif
static bool stage_prime_held, stage_prime_reserved;
static struct {
    unsigned ring, voice, frames;
    uint64_t deadline;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    volatile uint64_t completed_ms;
#endif
    struct stage_decoder next;
} stage_dma;

static int stage_fail(int error) { errno=error; return -1; }

static struct stage_source *stage_source(unsigned ring) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    return &stage_sources[ring-1];
#else
    return &stage_sources[(ring-1)/STAGE_PREPARED];
#endif
}

static unsigned stage_ring_frames(unsigned ring) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    return stage_banks[ring-1].frames;
#else
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
    if(ring>2*STAGE_PREPARED) return STAGE_MAX_RING;
#else
    (void)ring;
#endif
    return STAGE_RING;
#endif
}

static int stage_clamp(int value,int lo,int hi) {
    return value<lo ? lo : value>hi ? hi : value;
}

static struct stage_decoder stage_decode(unsigned ring,struct stage_decoder cursor,unsigned frames) {
    /* Public-domain YMZ arithmetic credited by KOS utils/wav2adpcm. */
    static const uint16_t scale[]={230,230,230,230,307,409,512,614};
    const struct stage_source *source=stage_source(ring);
    uint32_t real=source->frames-cursor.frame;
    if(real>frames) real=frames;
    for(unsigned i=0;i<real;i++) {
        uint32_t at=cursor.frame++;
        unsigned code=(source->adpcm[at/2]>>((at&1)*4))&15;
        unsigned level=code&7;
        int delta=((1+(int)(2*level))*cursor.step)>>3;
        if(delta>INT16_MAX) delta=INT16_MAX;
        cursor.predictor=stage_clamp(cursor.predictor+(code&8 ? -delta : delta),INT16_MIN,INT16_MAX);
        cursor.step=stage_clamp((cursor.step*scale[level])>>8,127,24576);
        stage_pcm[i]=(int16_t)cursor.predictor;
    }
    memset(stage_pcm+real,0,(frames-real)*sizeof *stage_pcm);
    return cursor;
}

static void stage_bank_set(unsigned ring,enum stage_bank_state state) {
    irq_mask_t irq=irq_disable();
    stage_banks[ring-1].state=state;
    irq_restore(irq);
}

static void stage_emit(unsigned id,int status,const struct dotr_stage_receipt *receipt,int error) {
    irq_mask_t irq=irq_disable();
    struct stage_mailbox *m=&stage_mail[id];
    m->status=status;
    m->receipt=*receipt;
    m->error=error;
    if(status==DOTR_STAGE_RETURNED) {
        m->stop=0;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        m->retire_side=0;
#endif
    }
    irq_restore(irq);
}

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
int dotr_stage_submit_pool(unsigned voice,unsigned slot,int group,unsigned cue,
                           const snd_channel_config_t *config,unsigned old_slot,
                           const struct dotr_stage_receipt *predecessor,unsigned *frames) {
    int side=long_source_side_for_slot(slot);
    int old_side=long_source_side_for_slot(old_slot);
    if(!predecessor || !predecessor->port || !config || !frames ||
       voice>=DOTR_SFX_PORTS || side<0 || (predecessor->address && old_side<0))
        return stage_fail(EINVAL);
    struct dotr_sfx_ring_rate rate;
    if(!dotr_sfx_ring_rate_plan(config->sample_rate,STAGE_REPLACEMENT_MS,&rate))
        return stage_fail(ENOTSUP);
    if(!stage_worker_started) return stage_fail(ENODEV);
    unsigned holds=predecessor->address ? (1u<<side)|(1u<<old_side) : 0;
    unsigned first=side*LONG_SOURCE_RINGS_PER_SIDE;
    unsigned end=first+LONG_SOURCE_RINGS_PER_SIDE;
    irq_mask_t irq=irq_disable();
    struct stage_mailbox *m=&stage_mail[voice];
    unsigned ring=first;
    const struct bank *bank=&slots[slot];
    if(!dotr_sfx_device_ready(slot,group) || cue>=bank->count) {
        irq_restore(irq);
        return stage_fail(ESTALE);
    }
    while(ring<end && (stage_banks[ring].state!=STAGE_READY ||
                       stage_banks[ring].frames!=rate.frames ||
                       stage_banks[ring].sample!=bank->cues[cue].sample_id ||
                       stage_banks[ring].generation!=bank->source_generation)) ++ring;
    int error=0;
    if(stage_prime_held || m->error || m->stop || m->incoming ||
       (m->receipt.port && m->status==DOTR_STAGE_PENDING)) error=EBUSY;
    else if((stage_replacement_sides&holds) || ring==end) error=EAGAIN;
    else {
        struct long_source_lease lease;
        error=pin_pooled_cue(slot,group,cue,ring,&lease);
        if(!error && lease.source.frames!=config->sample_count) {
            long_source_unpin(&lease);
            error=ESTALE;
        }
        if(!error) {
            stage_sources[ring]=(struct stage_source){.adpcm=lease.source.adpcm,
                .lease=lease,.rate=rate,.pan=config->pan,.replacement_sides=holds,
                .frames=lease.source.frames,.volume=config->volume,
                .head=stage_sources[ring].head};
            stage_replacement_sides|=holds;
            stage_banks[ring].state=STAGE_LENT;
            m->predecessor=*predecessor;
            m->receipt.port=predecessor->port;
            m->status=DOTR_STAGE_PENDING;
            m->incoming=ring+1;
            *frames=rate.frames;
        }
    }
    irq_restore(irq);
    if(error) return stage_fail(error);
    sem_signal(&stage_wake);
    return 0;
}
#else
int dotr_stage_submit(unsigned voice,unsigned cue,const struct dotr_stage_receipt *predecessor) {
    if(!predecessor || !predecessor->port || voice>=DOTR_SFX_PORTS)
        return stage_fail(EINVAL);
    unsigned first;
    if(cue==STAGE_CUE_0 || cue==STAGE_CUE_1) {
        if(!stage_matching_source) return stage_fail(ENODEV);
        first=cue==STAGE_CUE_0 ? 0 : STAGE_PREPARED;
    }
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
    else if(cue==STAGE_HIGH_CUE) {
        if(!stage_matching_high) return stage_fail(ENODEV);
        first=2*STAGE_PREPARED;
    }
#endif
    else return stage_fail(EINVAL);
    if(!stage_worker_started) return stage_fail(ENODEV);
    irq_mask_t irq=irq_disable();
    struct stage_mailbox *m=&stage_mail[voice];
    unsigned ring=first;
    while(ring<first+STAGE_PREPARED && stage_banks[ring].state!=STAGE_READY) ++ring;
    int error=0;
    if(stage_prime_held || m->error || m->stop || m->incoming ||
       (m->receipt.port && m->status==DOTR_STAGE_PENDING)) error=EBUSY;
    else if(ring==first+STAGE_PREPARED) error=EAGAIN;
    else {
        stage_banks[ring].state=STAGE_LENT;
        m->predecessor=*predecessor;
        m->receipt.port=predecessor->port;
        m->status=DOTR_STAGE_PENDING;
        m->incoming=ring+1;
    }
    irq_restore(irq);
    if(error) return stage_fail(error);
    sem_signal(&stage_wake);
    return 0;
}

#endif

int dotr_stage_inspect(unsigned voice,struct dotr_stage_receipt *receipt) {
    if(voice>=DOTR_SFX_PORTS || !receipt) return stage_fail(EINVAL);
    irq_mask_t irq=irq_disable();
    struct stage_mailbox m=stage_mail[voice];
    irq_restore(irq);
    if(!m.receipt.port) return stage_fail(EINVAL);
    if(m.error) return stage_fail(m.error);
    *receipt=m.receipt;
    return m.status;
}

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
static int stage_request_stop(unsigned voice,unsigned retire_side) {
#else
int dotr_stage_stop(unsigned voice) {
#endif
    if(voice>=DOTR_SFX_PORTS) return stage_fail(EINVAL);
    irq_mask_t irq=irq_disable();
    struct stage_mailbox *m=&stage_mail[voice];
    bool found=m->receipt.port!=0;
    if(found && m->status!=DOTR_STAGE_RETURNED) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        if(!m->stop || !retire_side) m->retire_side=retire_side;
#endif
        m->stop=1;
    }
    irq_restore(irq);
    if(!found) return stage_fail(EINVAL);
    sem_signal(&stage_wake);
    return 0;
}

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
int dotr_stage_stop(unsigned voice) { return stage_request_stop(voice,0); }

int dotr_stage_retire_pool(unsigned voice,unsigned slot) {
    int side=long_source_side_for_slot(slot);
    if(side<0) return stage_fail(EINVAL);
    return stage_request_stop(voice,side+1);
}
#endif

int dotr_stage_hold_prefill(int hold) {
    irq_mask_t irq=irq_disable();
    stage_prime_held=hold!=0;
    bool busy=hold && stage_prime_reserved;
    irq_restore(irq);
    if(!hold && stage_worker_started) sem_signal(&stage_wake);
    return busy ? stage_fail(EBUSY) : 0;
}

static bool stage_reserve_prime(void) {
    irq_mask_t irq=irq_disable();
    bool available=!stage_prime_held && !stage_prime_reserved;
    if(available) stage_prime_reserved=true;
    irq_restore(irq);
    return available;
}

static void stage_release_prime(void) {
    irq_mask_t irq=irq_disable();
    stage_prime_reserved=false;
    irq_restore(irq);
}

static uint64_t stage_travel(unsigned ring,uint64_t elapsed) {
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
    return dotr_sfx_ring_travel(stage_source(ring)->rate.bound_hz,elapsed);
#else
    (void)ring;
    return elapsed>=1000 ? UINT64_MAX : (11200*(elapsed+1)+999)/1000+2;
#endif
}

static bool stage_before_frontier(const struct stage_voice *v,uint64_t now) {
    return now>=v->after && v->consumed<v->committed &&
           stage_travel(v->ring,now-v->before)<v->committed-v->consumed;
}

static bool stage_slot_matches(const struct stage_voice *v,bool key_on) {
    uintptr_t reg=UINT32_C(0xa0700000)+v->channel*0x80u;
    uint32_t ctl=g2_read_32(reg);
    uint32_t address=((ctl&0x7fu)<<16)|(g2_read_32(reg+4)&0xffffu);
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
    if((g2_read_32(reg+0x18)&0xffffu)!=stage_source(v->ring)->rate.word) return false;
#endif
    return address==v->current.address && (ctl&0x4380u)==(key_on ? 0x4200u : 0x0200u) &&
           !(g2_read_32(reg+8)&0xffffu) && (g2_read_32(reg+0xc)&0xffffu)==v->current.frames &&
           (g2_read_32(reg+0x14)&31u)==31u;
}

static int stage_observe(const struct stage_voice *v,bool playing,snd_port_playback_state_t *s) {
    const struct dotr_stage_receipt *r=&v->current;
    if(snd_port_playback_get_state(r->port,STAGE_OBSERVE_MS,s)<0) return -1;
    if(s->port!=r->port || s->channel!=v->channel || s->session!=r->session ||
       s->start_token!=r->start_token || s->command_token!=r->command_token ||
       s->state!=(playing ? SND_PLAYBACK_ACTIVE : SND_PLAYBACK_STOPPED) ||
       s->key_on!=playing || s->position>=r->frames) return stage_fail(ESTALE);
    return 0;
}

static int stage_cursor(struct stage_voice *v) {
    snd_port_playback_state_t s;
    if(stage_observe(v,true,&s)<0) return -1;
    uint64_t begin=s.host_challenge_started_ms,end=s.host_observed_ms;
    if(begin<v->after || end<begin) return stage_fail(ESTALE);
    unsigned frames=v->current.frames;
    uint64_t bound=stage_travel(v->ring,end-v->before);
    uint32_t delta=(s.position+frames-v->consumed%frames)%frames;
    if(bound>=frames || delta>bound || delta>UINT32_MAX-v->consumed)
        return stage_fail(EOVERFLOW);
    v->consumed+=delta;
    v->before=begin;
    v->after=end;
    return stage_before_frontier(v,end) ? 0 : stage_fail(EPIPE);
}

static void stage_dma_complete(void *context) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    /* The terminal DMA IRQ runs before the owner can consume this signal.
     * At most one leg owns the stage buffer and its completion semaphore. */
    stage_dma.completed_ms=timer_ms_gettime64();
#endif
    sem_signal(context);
}

static void stage_start_dma(unsigned ring,unsigned voice,unsigned frames,uint32_t offset,
                            struct stage_decoder decoder) {
    bool prime=voice==DOTR_SFX_PORTS;
    if(stage_dma.ring || (prime && !stage_reserve_prime())) return;
    struct stage_decoder next=stage_decode(ring,decoder,frames);
    uint64_t now=timer_ms_gettime64();
    if(voice<DOTR_SFX_PORTS && !stage_before_frontier(&stage_voices[voice],now)) return;
    if(spu_dma_transfer(stage_pcm,stage_banks[ring-1].base+offset,frames*2,0,
                        stage_dma_complete,&stage_dma_done)<0) {
        if(prime) stage_release_prime();
        return;
    }
    stage_dma.ring=ring;
    stage_dma.voice=voice;
    stage_dma.frames=frames;
    stage_dma.deadline=now+STAGE_DMA_MS;
    stage_dma.next=next;
    if(voice==DOTR_SFX_PORTS) stage_bank_set(ring,STAGE_FILLING);
}

static void stage_finish_dma(uint64_t now) {
    if(!stage_dma.ring) return;
    bool complete=sem_trywait(&stage_dma_done)==0;
    unsigned voice=stage_dma.voice;
    if(voice<DOTR_SFX_PORTS) {
        struct stage_voice *v=&stage_voices[voice];
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        /* An early terminal receipt may wait behind another voice's
         * observation. Use that receipt against the old committed range. */
        uint64_t checked_at=complete ? stage_dma.completed_ms : now;
        if(!v->error) {
            if(complete && checked_at<stage_dma.deadline-STAGE_DMA_MS)
                v->error=ESTALE;
            else if(checked_at>=stage_dma.deadline)
                v->error=ETIMEDOUT;
            else if(!stage_before_frontier(v,checked_at))
                v->error=EPIPE;
        }
#else
        if(now>=stage_dma.deadline || !stage_before_frontier(v,now))
            v->error=now>=stage_dma.deadline ? ETIMEDOUT : EPIPE;
#endif
        if(complete && !v->error) {
            v->decode=stage_dma.next;
            v->committed+=stage_dma.frames;
        }
    } else if(complete) {
        stage_source(stage_dma.ring)->head=stage_dma.next;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        struct stage_source *source=stage_source(stage_dma.ring);
        irq_mask_t irq=irq_disable();
        int error=long_source_unpin(&source->lease);
        if(!error) {
            source->adpcm=NULL;
            source->lease=(struct long_source_lease){0};
        }
        stage_banks[stage_dma.ring-1].state=error || now>=stage_dma.deadline
            ? STAGE_PRIME_FAILED : STAGE_READY;
        irq_restore(irq);
#else
        stage_bank_set(stage_dma.ring,STAGE_READY);
#endif
        stage_release_prime();
    }
    /* There is no cancel/reset escape. Even after a missed deadline,
     * staging stays pinned until the callback for this leg arrives. */
    if(complete) stage_dma.ring=0;
}

static bool stage_dma_on(unsigned id) { return stage_dma.ring && stage_dma.voice==id; }

static void stage_lose(unsigned id,int error) {
    struct stage_voice *v=&stage_voices[id];
    v->phase=STAGE_LOST;
    stage_emit(id,DOTR_STAGE_PENDING,&v->current,error);
}

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
/* These exits run after the exact DMA callback, or before any admitted
 * DMA. For an applied START only a fetched successor or STOP fence can
 * take this path. Keep the slot closed if its source receipt is stale. */
static bool stage_pool_release(unsigned ring) {
    struct stage_source *source=stage_source(ring);
    irq_mask_t irq=irq_disable();
    int error=long_source_unpin(&source->lease);
    if(!error) {
        stage_replacement_sides&=~source->replacement_sides;
        *source=(struct stage_source){0};
        stage_banks[ring-1].state=STAGE_DIRTY;
    }
    irq_restore(irq);
    return !error;
}

static void stage_pool_release_predecessor(unsigned ring) {
    struct stage_source *source=stage_source(ring);
    irq_mask_t irq=irq_disable();
    stage_replacement_sides&=~source->replacement_sides;
    source->replacement_sides=0;
    irq_restore(irq);
}
#endif

static void stage_rejected(unsigned id) {
    struct stage_voice *v=&stage_voices[id];
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    if(!stage_pool_release(v->candidate)) { stage_lose(id,ESTALE); return; }
    irq_mask_t irq=irq_disable();
    struct stage_mailbox *m=&stage_mail[id];
    if(v->ring && m->retire_side &&
       m->retire_side!=stage_source(v->ring)->lease.side+1) {
        m->stop=0;
        m->retire_side=0;
    }
    irq_restore(irq);
#else
    stage_bank_set(v->candidate,STAGE_READY);
#endif
    v->candidate=0;
    v->current=v->predecessor;
    v->current.rejected=1;
    v->phase=v->ring ? STAGE_RUN : STAGE_IDLE;
    stage_emit(id,v->ring ? DOTR_STAGE_PLAYING : DOTR_STAGE_RETURNED,&v->current,0);
}

static void stage_begin(unsigned id,unsigned bank,const struct dotr_stage_receipt *old) {
    struct stage_voice *v=&stage_voices[id];
    v->predecessor=*old;
    v->candidate=bank;
    if(!v->ring) v->error=0;
    if(v->ring && (old->port!=v->current.port || old->session!=v->current.session ||
                  old->start_token!=v->current.start_token ||
                  old->command_token!=v->current.command_token || old->address!=v->current.address)) {
        stage_lose(id,ESTALE);
        return;
    }
    v->current.port=old->port;
    if(v->ring) {
        /* Same live-replacement guard as the proved private guest. */
        uint64_t limit=timer_ms_gettime64()+STAGE_REPLACEMENT_MS;
        if(stage_dma_on(id) || (!stage_before_frontier(v,limit) &&
           (stage_cursor(v)<0 || !stage_before_frontier(v,timer_ms_gettime64()+
                                 STAGE_REPLACEMENT_MS)))) {
            stage_rejected(id);
            return;
        }
    } else {
        snd_port_info_t info;
        if(snd_port_query(old->port,&info)<0 || info.channel_count!=1 ||
           (unsigned)info.channels[0]>=64) {
            stage_rejected(id);
            return;
        }
        v->channel=info.channels[0];
    }
    snd_channel_config_t c;
    if(snd_channel_config_init(&c)<0) { stage_rejected(id); return; }
    c.sample_address=stage_banks[bank-1].base;
    c.sample_count=c.loop_end=stage_ring_frames(bank);
    c.loop_enabled=true;
    c.format=SND_CHANNEL_SAMPLE_PCM16;
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
    c.sample_rate=stage_source(bank)->rate.hz;
#else
    c.sample_rate=STAGE_RATE;
#endif
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    c.pan=stage_source(bank)->pan;
#else
    c.pan=128;
#endif
    c.volume=stage_source(bank)->volume;
    v->origin=timer_ms_gettime64();
    if(snd_port_playback_start(old->port,&c,0,&v->operation)!=1) {
        stage_rejected(id);
        return;
    }
    v->observed=0;
    v->phase=STAGE_START_RESULT;
}

static int stage_result(struct stage_voice *v,bool stop) {
    const snd_port_operation_t *op=&v->operation;
    if(!v->observed) {
        snd_channel_observation_t r;
        if(snd_port_playback_poll(op,STAGE_OBSERVE_MS,&r)<0) return 0;
        if(r.session!=op->session || r.token!=op->token || r.channel!=v->channel ||
           (!stop && v->predecessor.session && op->session!=v->predecessor.session) ||
           r.operation!=(stop ? SND_OBSERVATION_STOP : SND_OBSERVATION_START))
            return stage_fail(ESTALE);
        v->rejected=r.result!=SND_OBSERVATION_APPLIED;
        uint32_t earlier=v->predecessor.command_token;
        if(v->rejected && (stop || r.result!=SND_OBSERVATION_BAD_CONFIG ||
           r.attribution_token!=earlier || r.attribution_kind!=(earlier ?
           SND_OBSERVATION_ATTR_MANAGED : SND_OBSERVATION_ATTR_NONE)))
            return stage_fail(ESTALE);
        if(!v->rejected && (r.attribution_kind!=SND_OBSERVATION_ATTR_MANAGED ||
           r.attribution_token!=op->token || r.key_on==stop)) return stage_fail(ESTALE);
        v->observed=1;
    }
    if(snd_port_playback_consume(op,STAGE_OBSERVE_MS)<0) return 0;
    return 1;
}

static void stage_start_result(unsigned id) {
    struct stage_voice *v=&stage_voices[id];
    int rc=stage_result(v,false);
    if(rc<0) { stage_lose(id,errno); return; }
    if(!rc) {
        if(v->ring && !v->error && !stage_before_frontier(v,timer_ms_gettime64()))
            v->error=EPIPE;
        return;
    }
    if(v->rejected) { stage_rejected(id); return; }
    if((v->predecessor.session && v->operation.session!=v->predecessor.session) ||
        v->operation.token<=v->predecessor.start_token) {
        stage_lose(id,ESTALE);
        return;
    }
    v->previous=v->ring;
    v->ring=v->candidate;
    v->candidate=0;
    v->current=(struct dotr_stage_receipt){.port=v->operation.port,
        .session=v->operation.session,.start_token=v->operation.token,
        .command_token=v->operation.token,.address=stage_banks[v->ring-1].base,
        .frames=stage_ring_frames(v->ring)};
    v->before=v->after=v->origin;
    v->consumed=0;
    v->committed=v->current.frames;
    v->decode=stage_source(v->ring)->head;
    v->phase=STAGE_ANCHOR;
}

static bool stage_fence(struct stage_voice *v) {
    const uintptr_t timer_b=UINT32_C(0xa0702894);
    snd_port_playback_state_t s;
    if(stage_observe(v,false,&s)<0 || !stage_slot_matches(v,false)) return false;
    uint64_t deadline=timer_ms_gettime64()+STAGE_OBSERVE_MS;
    uint32_t previous=g2_read_32(timer_b),ticks=0;
    while(timer_ms_gettime64()<deadline) {
        uint32_t now=g2_read_32(timer_b);
        if((now|previous)&0x700u) return false;
        ticks+=(now-previous)&0xffu;
        if(ticks>=STAGE_RELEASE_TICKS)
            return stage_observe(v,false,&s)==0 && !s.position && stage_slot_matches(v,false);
        previous=now;
        thd_pass();
    }
    return false;
}

static bool stage_take_stop(unsigned id,bool needed) {
    irq_mask_t irq=irq_disable();
    struct stage_mailbox *m=&stage_mail[id];
    bool stop=!m->incoming && (needed || m->stop);
    if(stop) {
        m->stop=1;
        m->status=DOTR_STAGE_PENDING;
    }
    irq_restore(irq);
    return stop;
}

static void stage_service_voice(unsigned id,uint64_t now) {
    struct stage_voice *v=&stage_voices[id];
    struct stage_mailbox *m=&stage_mail[id];
    irq_mask_t irq=irq_disable();
    unsigned incoming=m->incoming;
    struct dotr_stage_receipt old=m->predecessor;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    bool cancel=false;
    if(incoming) {
        cancel=m->stop!=0;
        m->incoming=0;
    }
#else
    m->incoming=0;
#endif
    irq_restore(irq);
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    if(cancel) {
        v->predecessor=old;
        v->candidate=incoming;
        stage_rejected(id);
    } else
#endif
    if(incoming) stage_begin(id,incoming,&old);

    switch(v->phase) {
        case STAGE_IDLE:
        case STAGE_LOST:
            break;
        case STAGE_START_RESULT:
            stage_start_result(id);
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
            /* The receipt is consumed. Attempt the same checked cursor
             * in this turn before surveying the other playing voices. */
            if(v->phase!=STAGE_ANCHOR) break;
            __attribute__((fallthrough));
#else
            break;
#endif
        case STAGE_ANCHOR:
            if(stage_cursor(v)<0) {
                if(errno!=ETIMEDOUT && errno!=EAGAIN) stage_lose(id,errno);
            } else if(v->consumed) {
                if(!stage_slot_matches(v,true)) { stage_lose(id,ESTALE); break; }
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
                if(v->previous && !stage_pool_release(v->previous)) { stage_lose(id,ESTALE); break; }
                stage_pool_release_predecessor(v->ring);
#else
                if(v->previous) stage_bank_set(v->previous,STAGE_DIRTY);
#endif
                v->previous=0;
                v->phase=STAGE_RUN;
                v->next_observation=now+35;
                stage_emit(id,DOTR_STAGE_PLAYING,&v->current,v->error);
            }
            break;
        case STAGE_RUN:
            if(stage_dma_on(id)) break;
            if(now>=v->next_observation && !v->error) {
                if(stage_cursor(v)<0 && errno!=ETIMEDOUT && errno!=EAGAIN) v->error=errno;
                v->next_observation=timer_ms_gettime64()+35;
            }
            if(!stage_before_frontier(v,timer_ms_gettime64()) && !v->error) v->error=EPIPE;
            if(stage_take_stop(id,v->error || v->consumed>=stage_source(v->ring)->frames+STAGE_DRAIN)) {
                if(v->error) stage_emit(id,DOTR_STAGE_PENDING,&v->current,v->error);
                if(snd_port_playback_stop(v->current.port,&v->operation)==0) {
                    v->observed=0;
                    v->phase=STAGE_STOP_RESULT;
                }
            } else if(!v->error && v->consumed>=v->committed-v->current.frames/2) {
                stage_start_dma(v->ring,id,v->current.frames/2,
                                (v->committed%v->current.frames)*2,v->decode);
            }
            break;
        case STAGE_STOP_RESULT: {
            int rc=stage_result(v,true);
            if(rc<0) stage_lose(id,errno);
            if(rc<=0) break;
            if(v->operation.session!=v->current.session ||
               v->operation.token<=v->current.start_token) { stage_lose(id,ESTALE); break; }
            v->current.command_token=v->operation.token;
            v->phase=STAGE_FENCE;
            break;
        }
        case STAGE_FENCE:
            if(stage_fence(v)) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
                if(!stage_pool_release(v->ring)) { stage_lose(id,ESTALE); break; }
#else
                stage_bank_set(v->ring,STAGE_DIRTY);
#endif
                v->ring=0;
                v->phase=STAGE_IDLE;
                stage_emit(id,DOTR_STAGE_RETURNED,&v->current,0);
            }
            break;
    }
}

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
/* The lease covers decoding, DMA and callback receipt. Once primed, an idle
 * ring keeps only its layout identity and decoder head. It cannot pin an old
 * bank during replacement or be lent to a different source. */
static bool stage_pool_prime_next(void) {
    if(stage_dma.ring) return false;
    for(unsigned i=0;i<STAGE_RINGS;i++) {
        irq_mask_t irq=irq_disable();
        struct stage_bank *bank=&stage_banks[i];
        struct long_source_lease lease;
        bool ready=!stage_prime_held && bank->frames && bank->state==STAGE_DIRTY &&
            !long_source_pin(i/LONG_SOURCE_RINGS_PER_SIDE,bank->generation,bank->sample,i,&lease);
        if(ready) {
            stage_sources[i]=(struct stage_source){.adpcm=lease.source.adpcm,
                .lease=lease,.frames=lease.source.frames};
        }
        irq_restore(irq);
        if(!ready) continue;
        stage_start_dma(i+1,DOTR_SFX_PORTS,bank->frames,0,(struct stage_decoder){.step=127});
        if(!stage_dma.ring) {
            if(long_source_unpin(&lease)) stage_bank_set(i+1,STAGE_PRIME_FAILED);
        }
        return true;
    }
    return false;
}
#endif

static void *stage_worker(void *unused) {
    (void)unused;
    for(;;) {
        stage_finish_dma(timer_ms_gettime64());
        bool active=stage_dma.ring!=0;
        for(unsigned i=0;i<DOTR_SFX_PORTS;i++) {
            stage_service_voice(i,timer_ms_gettime64());
            enum stage_phase phase=stage_voices[i].phase;
            if(phase!=STAGE_IDLE && phase!=STAGE_LOST) active=true;
        }
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        if(stage_pool_prime_next()) active=true;
#else
        if(!stage_dma.ring) for(unsigned i=0;i<STAGE_RINGS;i++) {
            /* Worker is the only producer of DIRTY; game only takes READY. */
            irq_mask_t irq=irq_disable();
            bool captured=stage_matching_source;
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
            if(i>=2*STAGE_PREPARED) captured=stage_matching_high;
#endif
            bool can_prime=captured && stage_banks[i].state==STAGE_DIRTY && !stage_prime_held;
            irq_restore(irq);
            if(can_prime) {
                stage_start_dma(i+1,DOTR_SFX_PORTS,stage_ring_frames(i+1),0,
                                (struct stage_decoder){.step=127});
                active=true;
                break;
            }
        }
#endif
        sem_wait_timed(&stage_wake,active ? 3 : 0);
    }
    return NULL;
}

static int stage_init_worker(void) {
    if(!stage_worker_started) {
        sem_init(&stage_dma_done,0);
        sem_init(&stage_wake,0);
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        for(unsigned i=0;i<LONG_SOURCE_CARD_SIDE;i++) {
            stage_side_aram[i]=snd_mem_malloc(long_source_aram_bytes(i));
            if(!stage_side_aram[i]) goto fail;
        }
#else
        for(unsigned i=0;i<STAGE_RINGS;i++) {
            stage_banks[i].base=snd_mem_malloc(2*stage_ring_frames(i+1));
            if(!stage_banks[i].base) goto fail;
        }
#endif
        if(!thd_create(true,stage_worker,NULL)) goto fail;
        stage_worker_started=true;
    }
    return 0;
fail:
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    for(unsigned i=0;i<LONG_SOURCE_SIDES;i++) if(stage_side_aram[i]) {
        snd_mem_free(stage_side_aram[i]);
        stage_side_aram[i]=0;
    }
#else
    for(unsigned i=0;i<STAGE_RINGS;i++) if(stage_banks[i].base) {
        snd_mem_free(stage_banks[i].base);
        stage_banks[i].base=0;
    }
#endif
    return stage_fail(ENOMEM);
}

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
static int stage_pool_configure(unsigned side,const struct long_source_plan *plan,
                                uint32_t generation) {
    if(plan->count && stage_init_worker()<0) return -1;
    if(!stage_worker_started) return 0;
    /* The card rings are needed only after the CARD00 sound group loads. */
    if(side==LONG_SOURCE_CARD_SIDE && plan->count && !stage_side_aram[side]) {
        stage_side_aram[side]=snd_mem_malloc(long_source_aram_bytes(side));
        if(!stage_side_aram[side]) return stage_fail(ENOMEM);
    }
    unsigned first=side*LONG_SOURCE_RINGS_PER_SIDE;
    irq_mask_t irq=irq_disable();
    for(unsigned i=0;i<LONG_SOURCE_RINGS_PER_SIDE;i++) {
        if(stage_banks[first+i].state==STAGE_FILLING ||
           stage_banks[first+i].state==STAGE_LENT) {
            irq_restore(irq);
            return stage_fail(EBUSY);
        }
    }
    uint32_t base=stage_side_aram[side];
    unsigned i=0;
    for(unsigned key=0;key<plan->keys;key++) {
        unsigned frames=plan->ring[key].frames;
        for(unsigned copy=0;copy<plan->ring[key].copies;copy++) {
            stage_banks[first+i++]=(struct stage_bank){.base=base,.frames=frames,
                .sample=plan->ring[key].sample,.generation=generation};
            base+=2*frames;
        }
    }
    while(i<LONG_SOURCE_RINGS_PER_SIDE) stage_banks[first+i++]=(struct stage_bank){0};
    stage_prime_held=false;
    irq_restore(irq);
    sem_signal(&stage_wake);
    return 0;
}

/* 0 means bank load still owns the transaction. Even a failed ring cannot
 * retire that load before the callback for another admitted prime. */
static int stage_pool_ready(unsigned side) {
    int result=1;
    unsigned first=side*LONG_SOURCE_RINGS_PER_SIDE;
    irq_mask_t irq=irq_disable();
    for(unsigned i=first;i<first+LONG_SOURCE_RINGS_PER_SIDE;i++) {
        const struct stage_bank *bank=&stage_banks[i];
        if(bank->state==STAGE_PRIME_FAILED) result=-1;
        else if(bank->frames && bank->state!=STAGE_READY && result>0) result=0;
    }
    if(result<0 && long_source_freeze(side)) result=0;
    irq_restore(irq);
    return result;
}
#else
static int stage_capture(unsigned i,const struct dotr_sfx_cue *cue) {
    unsigned level=((unsigned)cue->policy[0]<<7)|255u;
    if(level>16383u) level=16383u;
    unsigned volume=(level*255+8191)/16383;
    struct stage_source *source=&stage_sources[i];
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
    uint32_t hz=(dotr_voice_pitch(cue->policy[5],cue->policy[4]&127)*48000u+2048u)/4096u;
    struct dotr_sfx_ring_rate rate;
    if(!dotr_sfx_ring_rate_plan(hz,STAGE_REPLACEMENT_MS,&rate) ||
       rate.frames!=stage_ring_frames(i*STAGE_PREPARED+1)) return stage_fail(ENOTSUP);
    if(source->frames && source->rate.hz!=rate.hz) return stage_fail(ESTALE);
#endif
    if(source->frames) {
        if(source->frames!=cue->frames || source->volume!=volume ||
           memcmp(source->adpcm,cue->adpcm,cue->bytes)) return stage_fail(ESTALE);
    } else {
        memcpy(source->adpcm,cue->adpcm,cue->bytes);
        source->volume=volume;
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
        source->rate=rate;
#endif
        source->frames=cue->frames;
    }
    return 0;
}

int dotr_stage_prepare(const struct dotr_sfx_bank *bank,int member) {
    static const unsigned bytes[]={STAGE_BYTES_0,STAGE_BYTES_1};
    static const unsigned indices[]={STAGE_CUE_0,STAGE_CUE_1};
    struct dotr_sfx_cue cue[2];
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
    if(member==STAGE_HIGH_MEMBER) {
        if(!dotr_sfx_bank_cue(bank,STAGE_HIGH_CUE,&cue[0]) ||
           cue[0].loop_start!=UINT32_MAX || cue[0].frames!=2*STAGE_HIGH_BYTES ||
           cue[0].bytes!=STAGE_HIGH_BYTES || cue[0].policy[3]!=0x20 ||
           (dotr_voice_pitch(cue[0].policy[5],cue[0].policy[4]&127)*48000u+2048u)/4096u
                !=STAGE_HIGH_RATE) return stage_fail(EINVAL);
        if(stage_capture(2,&cue[0])<0 || stage_init_worker()<0) return -1;
        irq_mask_t irq=irq_disable();
        stage_matching_high=true;
        irq_restore(irq);
        dotr_stage_hold_prefill(0);
        return 0;
    }
#endif
#ifndef DOTR_DC_FLYCAST_MONSTER_SFX
    stage_matching_source=false;
#endif
    if(member!=STAGE_MEMBER) return stage_fail(EINVAL);
    for(unsigned i=0;i<2;i++) {
        if(!dotr_sfx_bank_cue(bank,indices[i],&cue[i]) ||
           cue[i].loop_start!=UINT32_MAX || cue[i].frames!=2*bytes[i] || cue[i].bytes!=bytes[i] ||
           cue[i].policy[3]!=STAGE_POLICY ||
           (dotr_voice_pitch(cue[i].policy[5],cue[i].policy[4]&127)*48000u+2048u)/4096u!=STAGE_RATE)
            return stage_fail(EINVAL);
    }
    for(unsigned i=0;i<2;i++) if(stage_capture(i,&cue[i])<0) return -1;
    if(stage_init_worker()<0) return -1;
    irq_mask_t irq=irq_disable();
    stage_matching_source=true;
    irq_restore(irq);
    dotr_stage_hold_prefill(0);
    return 0;
}

#endif
