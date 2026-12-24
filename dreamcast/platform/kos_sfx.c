/* Native replacement for the disc -> IOP staging -> sound RAM bank worker.
 * Only the validated payload enters wave RAM; CPU metadata stays resident. */
#include <dc/sound/sound.h>
#include <dc/spu.h>
#include <stdlib.h>
#include <string.h>
#include "dreamcast/file_disc.h"
#include "dreamcast/sfx_bank.h"
#include "dreamcast/sfx_device.h"
#include "dreamcast/sound_transition.h"
#ifdef DOTR_DC_AUDIO_PHASE_TRACE
#include <errno.h>
#include <malloc.h>

struct audio_phase_sample {
    enum dotr_audio_phase event;
    int slot;
    unsigned staging, heap_arena, heap_occupied, heap_lifetime_peak;
    int wave_error;
    unsigned wave_pool_base, wave_pool_size, wave_allocated;
    unsigned wave_blocks, wave_largest_free;
};

enum { AUDIO_PHASE_CAPACITY = 64 };
static volatile struct {
    unsigned used, dropped;
    struct audio_phase_sample samples[AUDIO_PHASE_CAPACITY];
} dotr_audio_phase_trace;

void dotr_audio_phase_sample(enum dotr_audio_phase event, int slot, unsigned staging) {
    unsigned at = dotr_audio_phase_trace.used;
    if(at >= AUDIO_PHASE_CAPACITY) {
        ++dotr_audio_phase_trace.dropped;
        return;
    }

    int saved = errno;
    struct mallinfo heap = mallinfo();
    snd_mem_status_t wave = {0};
    errno = 0;
    int result = snd_mem_get_status(&wave);
    int wave_error = result < 0 ? (errno ? errno : EIO) :
                     (wave.initialized ? 0 : ENODEV);
    errno = saved;

    dotr_audio_phase_trace.samples[at] = (struct audio_phase_sample) {
        .event = event, .slot = slot, .staging = staging,
        .heap_arena = heap.arena, .heap_occupied = heap.uordblks,
        .heap_lifetime_peak = heap.usmblks, .wave_error = wave_error,
        .wave_pool_base = wave.pool_base, .wave_pool_size = wave.pool_size,
        .wave_allocated = wave.allocated_bytes, .wave_blocks = wave.allocated_blocks,
        .wave_largest_free = wave.largest_free,
    };
    dotr_audio_phase_trace.used = at + 1;
}
#endif
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
#include <malloc.h>
#if !defined(DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE) || !defined(DOTR_DC_FLYCAST_MONSTER_SFX) ||     defined(DOTR_DC_FLYCAST_MONSTER_M168)
#error Select the pooled worker with the source cache and without the fixed monster profile.
#endif
#include "dreamcast/sfx_voice.h"
#include "kos_sfx_stage.h"
#elif defined(DOTR_DC_FLYCAST_STAGE_SFX) || defined(DOTR_DC_FLYCAST_MONSTER_SFX)
#include "kos_sfx_stage.inc"
#endif
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
#if !defined(DOTR_DC_FLYCAST_BANK_REUSE) ||     (defined(DOTR_DC_FLYCAST_MONSTER_SFX) && !defined(DOTR_DC_FLYCAST_MONSTER_POOL))
#error The long-source cache requires reusable bank arenas and a compatible worker.
#endif
#include "kos_sfx_long_sources.inc"
#endif
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
#include "kos_sfx_cloud.inc"
#endif

struct bank {
    struct dotr_device_sample *cues;
    unsigned count,base,member;
    int group,lent,published;
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    uint32_t source_generation;
#endif
#if defined(DOTR_DC_FLYCAST_MONSTER_SFX) && !defined(DOTR_DC_FLYCAST_MONSTER_POOL)
    int monster_source;
#endif
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    int unknown_loan;
#endif
};
static struct bank slots[4];
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
/* Keep the per-side arena reserved across bank generations. The pooled
 * layout includes that bank's native waveform and checked PCM rings. */
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
enum { MONSTER_ARENA_BYTES=282336 };
#else
enum { MONSTER_ARENA_BYTES=174816 };
#endif
static uint32_t monster_arena[2];
#endif
static struct {
    int active;
    unsigned slot,bytes;
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    int waiting_for_source;
    struct long_source_plan source_plan;
#endif
#if defined(DOTR_DC_FLYCAST_MONSTER_SFX) && !defined(DOTR_DC_FLYCAST_MONSTER_POOL)
    int waiting_for_monster;
#endif
    struct dotr_sfx_read read;
    struct bank bank;
    spu_transfer_request_t *dma;
    enum { BANK_META, BANK_SOFTWARE, BANK_WAVES } phase;
    struct { unsigned file, bytes, dest; } spans[255];
    const uint8_t *waves[255];
    unsigned char software[255];
    unsigned sample, consumed, completed, chunk;
    void *io;
    uint8_t *scratch;
    int cold;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    bool waiting_for_primes;
#endif
} transfer;

static void discard(struct bank *b) {
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    if(b->base!=monster_arena[0] && b->base!=monster_arena[1])
#endif
        if(b->base) snd_mem_free(b->base);
    free(b->cues);
    *b=(struct bank){0};
}

int dotr_sfx_device_busy(void) {
    return transfer.active;
}

int dotr_sfx_device_clear(void) {
    if(transfer.active) return 0;
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
    if(dotr_sfx_cloud_quiesce()<0) return 0;
#endif
    for(unsigned i=0;i<4;i++) if(slots[i].lent) return 0;
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    for(unsigned side=0;side<LONG_SOURCE_SIDES;side++) {
        if(!long_source_freeze(side)) continue;
        /* A refused clear must not suspend admission on still-published banks. */
        for(unsigned i=0;i<=side;i++) {
            const struct bank *b=&slots[long_source_slot_for_side(i)];
            if(b->published && b->source_generation)
                long_source_resume(i,b->source_generation);
        }
        return 0;
    }
#endif
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    for(unsigned side=0;side<2;side++) long_source_drop_waves(side);
#endif
    for(unsigned i=0;i<4;i++) discard(&slots[i]);
    return 1;
}

int dotr_debug_system_cues(void) {
    return slots[0].published ? slots[0].count : 0;
}

int dotr_sfx_device_ready(unsigned slot,int group) {
    return !transfer.active && slot<4 && slots[slot].published && slots[slot].group==group;
}

#if defined(DOTR_DC_FLYCAST_MONSTER_SFX) && !defined(DOTR_DC_FLYCAST_MONSTER_POOL)
int dotr_sfx_device_monster_source(unsigned slot,int group) {
    return dotr_sfx_device_ready(slot,group) && slots[slot].monster_source
        ? slots[slot].member : 0;
}
#endif

int dotr_sfx_device_sample(unsigned slot,int group,unsigned cue,struct dotr_device_sample *out) {
    if(!out || !dotr_sfx_device_ready(slot,group) || cue>=slots[slot].count) return 0;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    if(!slots[slot].cues[cue].address) return 0; /* CPU source only. */
#endif
    *out=slots[slot].cues[cue];
    slots[slot].lent=1;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    slots[slot].unknown_loan=1;
#endif
    return 1;
}

#ifdef DOTR_DC_FLYCAST_BANK_REUSE
void dotr_sfx_device_lend_managed(unsigned slot) {
    slots[slot].lent=1;
}
#endif

int dotr_sfx_device_pair(unsigned slot,unsigned cue,unsigned second,int *group,
                         struct dotr_device_sample *sample) {
    if(slot>=4 || !group || !sample || !dotr_sfx_device_ready(slot,slots[slot].group) ||
       cue>=slots[slot].count || second>=slots[slot].count) return 0;
    *group=slots[slot].group;
    *sample=slots[slot].cues[cue];
    return 1;
}

int dotr_sfx_device_reselect(unsigned slot,int group,unsigned member) {
    if(transfer.active || slot>=4) return 0;
    struct bank *bank=&slots[slot];
    /* A refused replacement can unpublish the view while keeping its
       exact uploaded bank and any existing sample loans intact. */
    if(!bank->base || !bank->cues || bank->group!=group || bank->member!=member) return 0;
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    int side=long_source_side_for_slot(slot);
    if(side>=0 && bank->source_generation &&
       long_source_resume(side,bank->source_generation)) return 0;
#endif
    bank->published=1;
    return 1;
}

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
static int pin_pooled_cue(unsigned slot,int group,unsigned cue,unsigned ring,
                          struct long_source_lease *out) {
    int side=long_source_side_for_slot(slot);
    if(side<0 || !dotr_sfx_device_ready(slot,group) || cue>=slots[slot].count)
        return ESTALE;
    const struct bank *b=&slots[slot];
    return long_source_pin(side,b->source_generation,b->cues[cue].sample_id,ring,out);
}
#include "kos_sfx_stage.inc"
#endif

static int begin_read(unsigned slot,int group,unsigned member) {
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
    if(slot==0 && dotr_sfx_cloud_quiesce()<0) return 0;
#endif
    /* Old addresses remain owned, but a failed replacement is never a new
     * ready generation, including a forced reload of the same group. */
    struct bank *old=&slots[slot];
    old->published=0;
    if(old->lent) {
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
        if(slot<2 || old->unknown_loan ||
           !dotr_sfx_retire_bank(slot,old->base,MONSTER_ARENA_BYTES)) return 0;
#else
        return 0;
#endif
    }
    if(!dotr_sfx_meta_begin(&transfer.read,slot,member)) return 0;
    transfer.slot=slot;
    transfer.bank.group=group;
    transfer.bank.member=member;
    transfer.active=1;
    dotr_audio_phase_sample(DOTR_AUDIO_BANK_READ, slot, 32);
    return 1;
}

int dotr_sfx_device_begin(unsigned slot,int group,unsigned member) {
    if(transfer.active || slot>=4) return 0;
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    int side=long_source_side_for_slot(slot);
    if(side>=0 && long_source_freeze(side)==EBUSY) {
        slots[slot].published=0;
        transfer.slot=slot;
        transfer.bank.group=group;
        transfer.bank.member=member;
        transfer.waiting_for_source=1;
        transfer.active=1;
        return 1;
    }
#endif
#if defined(DOTR_DC_FLYCAST_MONSTER_SFX) && !defined(DOTR_DC_FLYCAST_MONSTER_POOL)
    if(slots[slot].monster_source && !dotr_sfx_retire_monster(slot)) {
        slots[slot].published=0;
        transfer.slot=slot;
        transfer.bank.group=group;
        transfer.bank.member=member;
        transfer.waiting_for_monster=1;
        transfer.active=1;
        return 1;
    }
#endif
    return begin_read(slot,group,member);
}

enum { BANK_CHUNK=32768 };

/* Pooled waves occupy complete GD sectors. Read the padded tail into
 * owned scratch, but charge and submit only the 32-byte AICA span. */
static unsigned disc_span(unsigned bytes) {
    return transfer.read.pool_index ? (bytes+DOTR_SFX_SECTOR-1)&~(DOTR_SFX_SECTOR-1u) : bytes;
}

static unsigned scratch_bytes(void) {
    return transfer.bytes<BANK_CHUNK ? disc_span(transfer.bytes) : BANK_CHUNK;
}

int dotr_sfx_device_begin_boot(void) {
    if(transfer.active) return 0;
    for(unsigned i=0;i<4;i++) if(slots[i].base) return 0;
    if(!dotr_sfx_device_begin(0,0,0)) return 0;
    transfer.cold=1;
    return 1;
}

/* Select software borrowers by the same cue identities and lengths as their
 * publishers. No pointer into a pretend whole-file allocation is formed. */
#if defined(DOTR_DC_SFX_RING_WORKER) || defined(DOTR_DC_FLYCAST_CLOUD_SFX)
static void keep_cue(unsigned cue,unsigned bytes) {
    struct dotr_sfx_cue c;
    if(dotr_sfx_bank_cue(&transfer.read.bank,cue,&c) && c.bytes==bytes)
        transfer.software[c.sample]=1;
}
#endif

static int plan_samples(void) {
    const struct dotr_sfx_bank *bank=&transfer.read.bank;
    struct bank *b=&transfer.bank;
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    int side=long_source_side_for_slot(transfer.slot);
    if(side>=0 && long_source_plan(bank,side,b->group==0 && b->member==0,
                                  &transfer.source_plan)) return 0;
    for(unsigned i=0;i<transfer.source_plan.count;i++)
        transfer.software[transfer.source_plan.entry[i].sample]=1;
#endif
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
    if(transfer.slot==0 && b->group==0) {
        keep_cue(CLOUD_FIRST_CUE,CLOUD_BYTES); keep_cue(CLOUD_FIRST_CUE+1,CLOUD_BYTES);
    }
#endif
#if defined(DOTR_DC_FLYCAST_STAGE_SFX) || (defined(DOTR_DC_FLYCAST_MONSTER_SFX) && !defined(DOTR_DC_FLYCAST_MONSTER_POOL))
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
    if(transfer.slot>=2 && b->member==STAGE_MEMBER) {
#else
    if(!transfer.slot && b->group==STAGE_MEMBER) {
#endif
        keep_cue(STAGE_CUE_0,STAGE_BYTES_0); keep_cue(STAGE_CUE_1,STAGE_BYTES_1);
    }
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
    if(transfer.slot>=2 && b->member==STAGE_HIGH_MEMBER) keep_cue(STAGE_HIGH_CUE,STAGE_HIGH_BYTES);
#endif
#endif
    for(unsigned i=0;i<bank->samples;i++) {
        unsigned file,n;
        if(!dotr_sfx_sample_span(bank,i,&file,&n)) return 0;
        transfer.spans[i].file=file;
        transfer.spans[i].bytes=(n+31)&~31u;
        transfer.spans[i].dest=transfer.bytes;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        if(transfer.source_plan.count && n*2>LONG_SOURCE_LAST_NATIVE_FRAME) {
            unsigned j=0;
            while(j<transfer.source_plan.count && transfer.source_plan.entry[j].sample!=i) ++j;
            if(j==transfer.source_plan.count) return 0;
            transfer.spans[i].dest=UINT32_MAX;
            continue;
        }
#endif
        transfer.bytes+=transfer.spans[i].bytes;
    }
    if(!transfer.bytes) return 0;
    transfer.phase=BANK_SOFTWARE;
    return 1;
}

/* Only separately owned software voices retain their source. All other
 * samples are represented exclusively by offsets and lengths on the SH-4. */
static int read_software(void) {
    while(transfer.sample<transfer.read.bank.samples) {
        unsigned i=transfer.sample;
        if(transfer.software[i]) {
            unsigned n=disc_span(transfer.spans[i].bytes);
            if(!transfer.io) {
                uint8_t *p=aligned_alloc(32,n);
                if(!p) return -1;
                transfer.waves[i]=p;
                transfer.io=dotr_disc_submit(transfer.read.fd,transfer.spans[i].file,p,n);
                return transfer.io ? 0 : -1;
            }
            int done=dotr_disc_retire(transfer.io,n);
            if(!done) return 0;
            transfer.io=NULL;
            if(done<0) return -1;
        }
        ++transfer.sample;
    }
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    for(unsigned i=0;i<transfer.source_plan.count;i++) {
        struct long_source_entry *e=&transfer.source_plan.entry[i];
        e->adpcm=transfer.waves[e->sample];
    }
#endif
    return 1;
}

static int reserve_bank(void) {
    struct bank *b=&transfer.bank,*old=&slots[transfer.slot];
    const struct dotr_sfx_bank *bank=&transfer.read.bank;
    b->count=bank->cues;
    if(!(b->cues=calloc(b->count,sizeof *b->cues))) return 0;
    /* The boot caller owns this barrier before media/voice service starts.
     * A sector-cooked hardware prefix can load straight to an unpublished
     * sound allocation. Never infer a cold phase from an empty slot. */
    if(transfer.cold && bank->image[3]=='2') {
        unsigned first=transfer.spans[0].file;
        for(unsigned i=0;i<bank->samples;i++)
            if(transfer.spans[i].dest!=UINT32_MAX &&
               transfer.spans[i].file-first!=transfer.spans[i].dest) return 0;
        if(!dotr_disc_load_wave(transfer.read.fd,transfer.read.bytes,first,
                                (transfer.bytes+2047)&~2047u,&b->base)) return 0;
        transfer.completed=transfer.bytes;
    } else {
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
        if(transfer.slot>=2) {
            unsigned side=transfer.slot-2;
            unsigned capacity=MONSTER_ARENA_BYTES;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
            capacity-=transfer.source_plan.ring_bytes;
#endif
            if(transfer.bytes>capacity) return 0;
            if(!monster_arena[side]) monster_arena[side]=snd_mem_malloc(MONSTER_ARENA_BYTES);
            b->base=monster_arena[side];
        } else
#endif
        {
            b->base=snd_mem_malloc(transfer.bytes);
            if(!b->base && old->base && !old->lent) {
                discard(old); b->base=snd_mem_malloc(transfer.bytes);
            }
        }
        if(!b->base) return 0;
        transfer.scratch=aligned_alloc(32,scratch_bytes());
        if(!transfer.scratch) return 0;
    }
    for(unsigned i=0;i<b->count;i++) {
        struct dotr_sfx_cue c;
        if(!dotr_sfx_bank_cue(bank,i,&c)) return 0;
        unsigned dst=transfer.spans[c.sample].dest;
        if(dst!=UINT32_MAX) b->cues[i].address=b->base+dst;
        b->cues[i].frames=c.frames; b->cues[i].loop_start=c.loop_start;
        memcpy(b->cues[i].policy,c.policy,6);
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        b->cues[i].sample_id=c.sample;
#endif
    }
    transfer.sample=0;
    transfer.phase=BANK_WAVES;
#ifdef DOTR_DC_AUDIO_PHASE_TRACE
    unsigned staging=(transfer.read.directory_bytes+31)&~31u;
    if(transfer.scratch) staging+=scratch_bytes();
    for(unsigned i=0;i<bank->samples;i++)
        if(transfer.waves[i]) staging+=disc_span(transfer.spans[i].bytes);
    dotr_audio_phase_sample(DOTR_AUDIO_BANK_DMA,transfer.slot,staging);
#endif
    return 1;
}

static int pump_waves(void) {
    if(transfer.completed==transfer.bytes) return 1;
    if(transfer.dma) {
        spu_transfer_status_t s;
        if(spu_transfer_get_status(transfer.dma,&s)<0 || s.state==SPU_TRANSFER_QUEUED ||
           s.state==SPU_TRANSFER_RUNNING || s.callback_pending) return 0;
        int exact=s.state==SPU_TRANSFER_COMPLETE && !s.result &&
            s.requested_bytes==transfer.chunk && s.completed_bytes==transfer.chunk;
        if(spu_transfer_destroy(transfer.dma)<0) return 0;
        transfer.dma=NULL;
        if(!exact) return -1;
        transfer.completed+=transfer.chunk;
        if(transfer.completed==transfer.bytes) return 1;
    }
    if(!transfer.io) {
        unsigned n=0, first=0;
        while(transfer.sample<transfer.read.bank.samples && n<BANK_CHUNK) {
            unsigned i=transfer.sample;
            if(transfer.spans[i].dest==UINT32_MAX) { ++transfer.sample; continue; }
            unsigned pos=transfer.spans[i].file+transfer.consumed;
            if(n && pos!=first+n) break;
            if(!n) first=pos;
            unsigned take=transfer.spans[i].bytes-transfer.consumed;
            if(take>BANK_CHUNK-n) take=BANK_CHUNK-n;
            n+=take; transfer.consumed+=take;
            if(transfer.consumed==transfer.spans[i].bytes) {
                ++transfer.sample; transfer.consumed=0;
            }
        }
        if(!n || n>transfer.bytes-transfer.completed) return -1;
        transfer.chunk=n;
        transfer.io=dotr_disc_submit(transfer.read.fd,first,transfer.scratch,disc_span(n));
        if(!transfer.io) return -1;
    }
    int done=dotr_disc_retire(transfer.io,disc_span(transfer.chunk));
    if(!done) return 0;
    transfer.io=NULL;
    if(done<0 || spu_memload_async(transfer.bank.base+transfer.completed,transfer.scratch,
           transfer.chunk,SPU_TRANSFER_DMA,5000,NULL,NULL,&transfer.dma)<0) return -1;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    if(transfer.bank.base==slots[transfer.slot].base) discard(&slots[transfer.slot]);
#endif
    return 0;
}

static int pump_bank(void) {
    if(transfer.phase==BANK_META) {
        int done=dotr_sfx_meta_poll(&transfer.read,transfer.waves);
        if(done<=0) return done;
        if(!plan_samples()) return -1;
    }
    if(transfer.phase==BANK_SOFTWARE) {
        int done=read_software();
        if(done<=0) return done;
        if(!reserve_bank()) return -1;
    }
    return pump_waves();
}

int dotr_sfx_device_poll(void) {
    int ok=0;
    if(!transfer.active) return -1;
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    int side=long_source_side_for_slot(transfer.slot);
    if(transfer.waiting_for_source) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        if(!dotr_sfx_retire_monster(transfer.slot)) return 0;
#endif
        if(long_source_freeze(side)) return 0;
        transfer.waiting_for_source=0;
        if(begin_read(transfer.slot,transfer.bank.group,transfer.bank.member)) return 0;
        memset(&transfer,0,sizeof transfer);
        return -1;
    }
#endif
#if defined(DOTR_DC_FLYCAST_MONSTER_SFX) && !defined(DOTR_DC_FLYCAST_MONSTER_POOL)
    if(transfer.waiting_for_monster) {
        if(!dotr_sfx_retire_monster(transfer.slot)) return 0;
        transfer.waiting_for_monster=0;
        if(begin_read(transfer.slot,transfer.bank.group,transfer.bank.member)) return 0;
        memset(&transfer,0,sizeof transfer);
        return -1;
    }
#endif
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    if(transfer.waiting_for_primes) {
        int ready=stage_pool_ready(side);
        if(!ready) return 0;
        ok=ready>0;
    } else
#endif
    {
        int ready=pump_bank();
        if(!ready) return 0;
        ok=ready>0;
    }
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    if(ok && side>=0
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
       && !transfer.waiting_for_primes
#endif
       ) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        uint32_t pcm_base=side<LONG_SOURCE_SYSTEM_SIDE ?
            transfer.bank.base+MONSTER_ARENA_BYTES-transfer.source_plan.ring_bytes : 0;
#endif
        if(long_source_install(side,&transfer.source_plan,&transfer.bank.source_generation,
                               transfer.waves,transfer.read.bank.samples))
            ok=0;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        else if(stage_pool_configure(side,&transfer.source_plan,transfer.bank.source_generation,
                                     pcm_base)<0) {
            long_source_freeze(side);
            ok=0;
        } else if(transfer.source_plan.keys) {
            transfer.waiting_for_primes=true;
            return 0;
        }
#endif
    }
#endif
    if(ok) {
#ifdef DOTR_DC_FLYCAST_STAGE_SFX
        if(transfer.slot==0) dotr_stage_prepare(&transfer.read.bank,transfer.bank.group);
#endif
#if defined(DOTR_DC_FLYCAST_MONSTER_SFX) && !defined(DOTR_DC_FLYCAST_MONSTER_POOL)
        if(transfer.slot>=2 && (transfer.bank.member==STAGE_MEMBER
#ifdef DOTR_DC_FLYCAST_MONSTER_M168
            || transfer.bank.member==STAGE_HIGH_MEMBER
#endif
            ))
            transfer.bank.monster_source=
                dotr_stage_prepare(&transfer.read.bank,transfer.bank.member)==0;
#endif
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
        if(transfer.slot==0) cloud_publish(&transfer.read.bank,transfer.bank.group);
#endif
        discard(&slots[transfer.slot]);
        transfer.bank.published=1;
        slots[transfer.slot]=transfer.bank;
    } else {
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
        if(transfer.slot>=2 && transfer.bank.source_generation && !long_source_freeze(side))
            long_source_drop_waves(side);
#endif
        discard(&transfer.bank);
    }
    free(transfer.scratch);
    for(unsigned i=0;i<transfer.read.bank.samples;i++) free((void *)transfer.waves[i]);
    dotr_sfx_meta_close(&transfer.read);
    dotr_audio_phase_sample(ok ? DOTR_AUDIO_BANK_PUBLISHED : DOTR_AUDIO_BANK_FAILED,
                            transfer.slot, 0);
    memset(&transfer,0,sizeof transfer);
    return ok ? 1 : -1;
}
