/* Native replacement for the disc -> IOP staging -> sound RAM bank worker.
 * Only the validated payload enters wave RAM; CPU metadata stays resident. */
#include <dc/sound/sound.h>
#include <dc/spu.h>
#include <stdlib.h>
#include <string.h>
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
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    bool waiting_for_primes;
    uint8_t *compact;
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
    for(unsigned i=0;i<4;i++) discard(&slots[i]);
    return 1;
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
    if(!dotr_sfx_read_begin(&transfer.read,slot,member)) return 0;
    transfer.slot=slot;
    transfer.bank.group=group;
    transfer.bank.member=member;
    transfer.active=1;
    dotr_audio_phase_sample(DOTR_AUDIO_BANK_READ, slot, transfer.read.bytes);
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

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
enum { SFB_MAX_SAMPLES=255 };

/* Build an aligned native wave prefix without modifying the original
 * SFB. Both the source installer and cloud owner still need its bytes. */
static int compact_wave(const struct dotr_sfx_bank *bank,uint32_t *offsets) {
    struct {
        const uint8_t *source;
        unsigned bytes;
    } native[SFB_MAX_SAMPLES]={0};
    for(unsigned i=0;i<bank->samples;i++) offsets[i]=UINT32_MAX;
    for(unsigned i=0;i<bank->cues;i++) {
        struct dotr_sfx_cue cue;
        if(!dotr_sfx_bank_cue(bank,i,&cue)) return 0;
        if(cue.frames<=LONG_SOURCE_LAST_NATIVE_FRAME) {
            native[cue.sample].source=cue.adpcm;
            native[cue.sample].bytes=cue.bytes;
            continue;
        }
        /* Reject any long source left outside the checked CPU plan. */
        unsigned source=0;
        while(source<transfer.source_plan.count &&
              transfer.source_plan.entry[source].sample!=cue.sample) ++source;
        if(source==transfer.source_plan.count) return 0;
    }
    unsigned bytes=0;
    for(unsigned i=0;i<bank->samples;i++) {
        if(!native[i].source) continue;
        offsets[i]=bytes;
        bytes+=(native[i].bytes+31)&~31u;
    }
    if(!bytes) return 0;
    transfer.compact=memalign(32,bytes);
    if(!transfer.compact) return 0;
    for(unsigned i=0;i<bank->samples;i++) {
        if(!native[i].source) continue;
        unsigned size=(native[i].bytes+31)&~31u;
        memcpy(transfer.compact+offsets[i],native[i].source,size);
    }
    transfer.bytes=bytes;
    return 1;
}
#endif

static int upload(void) {
    struct dotr_sfx_read *r=&transfer.read;
    struct bank *b=&transfer.bank, *old=&slots[transfer.slot];
#ifdef DOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE
    int side=long_source_side_for_slot(transfer.slot);
    if(side>=0 && long_source_plan(&r->bank,side,b->group==0 && b->member==0,
                                   &transfer.source_plan)) return 0;
#endif
    /* bank_open checked every table entry and its exact aligned range. */
    unsigned start=(32+8*r->bank.cues+16*r->bank.samples+31)&~31u;
    transfer.bytes=r->bytes-start;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    uint32_t offsets[SFB_MAX_SAMPLES];
    if(side==LONG_SOURCE_CARD_SIDE && transfer.source_plan.count) {
        const struct long_source_entry *long_cue=&transfer.source_plan.entry[0];
        unsigned offset=(unsigned)(long_cue->adpcm-r->storage);
        /* The finite cue occupies the last aligned sample. Keep its
         * Yamaha bytes in the CPU cache instead of uploading them twice. */
        if(offset<=start || ((offset+long_cue->frames/2+31)&~31u)!=r->bytes)
            return 0;
        transfer.bytes=offset-start;
    } else if(transfer.source_plan.count) {
        if(!compact_wave(&r->bank,offsets)) return 0;
    }
#endif
    b->count=r->bank.cues;
    b->cues=calloc(b->count,sizeof *b->cues);
    if(!b->cues) return 0;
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
            /* Under pressure only reclaim a bank never lent to an AICA voice. */
            discard(old);
            b->base=snd_mem_malloc(transfer.bytes);
        }
    }
    if(!b->base) return 0;
    for(unsigned i=0;i<b->count;i++) {
        struct dotr_sfx_cue c;
        if(!dotr_sfx_bank_cue(&r->bank,i,&c)) return 0;
        unsigned offset=(unsigned)(c.adpcm-(r->storage+start));
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        if(transfer.compact) {
            offset=offsets[c.sample];
            if(offset!=UINT32_MAX) b->cues[i].address=b->base+offset;
        } else if(offset>=transfer.bytes) {
            if(side!=LONG_SOURCE_CARD_SIDE || i!=DOTR_CARD_LONG_CUE ||
               c.sample!=transfer.source_plan.entry[0].sample) return 0;
        } else
#endif
            b->cues[i].address=b->base+offset;
        b->cues[i].frames=c.frames;
        b->cues[i].loop_start=c.loop_start;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        b->cues[i].sample_id=c.sample;
#endif
        memcpy(b->cues[i].policy,c.policy,6);
    }
    if(spu_memload_async(b->base,
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
                         transfer.compact ? transfer.compact : r->storage+start,
#else
                         r->storage+start,
#endif
                         transfer.bytes,
                         SPU_TRANSFER_DMA,5000,NULL,NULL,&transfer.dma)<0) return 0;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    dotr_audio_phase_sample(DOTR_AUDIO_BANK_DMA, transfer.slot,
                           r->bytes+(transfer.compact ? transfer.bytes : 0));
#else
    dotr_audio_phase_sample(DOTR_AUDIO_BANK_DMA, transfer.slot, r->bytes);
#endif
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    /* Once admitted, even a failed DMA can overwrite this view. */
    if(b->base==old->base) discard(old);
#endif
    return 1;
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
    if(!transfer.dma) {
        int disc=dotr_sfx_read_poll(&transfer.read);
        if(!disc || (disc>0 && upload())) return 0;
    } else {
        spu_transfer_status_t s;
        if(spu_transfer_get_status(transfer.dma,&s)<0 ||
           s.state==SPU_TRANSFER_QUEUED || s.state==SPU_TRANSFER_RUNNING ||
           s.callback_pending) return 0;
        ok=s.state==SPU_TRANSFER_COMPLETE && !s.result &&
           s.requested_bytes==transfer.bytes && s.completed_bytes==transfer.bytes;
        if(spu_transfer_destroy(transfer.dma)<0) return 0;
        transfer.dma=NULL;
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
        if(long_source_install(side,&transfer.source_plan,&transfer.bank.source_generation))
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
    } else discard(&transfer.bank);
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    free(transfer.compact);
#endif
    dotr_sfx_read_drop(&transfer.read);
    dotr_audio_phase_sample(ok ? DOTR_AUDIO_BANK_PUBLISHED : DOTR_AUDIO_BANK_FAILED,
                            transfer.slot, 0);
    memset(&transfer,0,sizeof transfer);
    return ok ? 1 : -1;
}
