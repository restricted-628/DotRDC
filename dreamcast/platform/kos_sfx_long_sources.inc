/* Private DotR monster source cache. The game owns bank installation and
 * the worker holds one source token per borrowed ring. CPU source storage
 * has a separate lifetime from a device ring or a waveform DMA request. */
#include <arch/irq.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "dreamcast/sfx_bank.h"

enum {
    LONG_SOURCE_MONSTER_SAMPLES = 2,
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    LONG_SOURCE_SAMPLES = 4,
#else
    LONG_SOURCE_SAMPLES = LONG_SOURCE_MONSTER_SAMPLES,
#endif
    LONG_SOURCE_BYTES = 106806,
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    LONG_SOURCE_SIDES = 4,
    LONG_SOURCE_SYSTEM_SIDE = 2,
    LONG_SOURCE_CARD_SIDE = 3,
    LONG_SOURCE_SYSTEM_BYTES = 175616,
    LONG_SOURCE_CARD_BYTES = DOTR_CARD_LONG_FRAMES/2,
    LONG_SOURCE_CARD_ARAM = 2*2*8192,
    LONG_SOURCE_SYSTEM_ARAM = 12*2*8192,
    LONG_SOURCE_MONSTER_RINGS = 10,
    LONG_SOURCE_RINGS_PER_SIDE = 12,
    LONG_SOURCE_RINGS = LONG_SOURCE_SIDES*LONG_SOURCE_RINGS_PER_SIDE,
    LONG_SOURCE_ARAM_PER_SIDE = 212992,
#else
    LONG_SOURCE_SIDES = 2,
    LONG_SOURCE_RINGS = 6,
#endif
    LONG_SOURCE_LAST_NATIVE_FRAME = 65534
};

struct long_source_entry {
    const uint8_t *adpcm;
    uint32_t frames;
    uint16_t sample;
};

struct long_source_plan {
    struct long_source_entry entry[LONG_SOURCE_SAMPLES];
    unsigned count, bytes;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    struct {
        unsigned sample, frames, copies;
    } ring[LONG_SOURCE_RINGS_PER_SIDE];
    unsigned keys, ring_bytes;
#endif
};

struct long_source_side {
    struct long_source_plan bank;
    uint32_t generation, serial;
    uint32_t owners[LONG_SOURCE_RINGS];
    bool accepting;
};

struct long_source_lease {
    struct long_source_entry source;
    uint32_t generation, serial;
    unsigned side, ring;
};

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
#include "kos_sfx_ring_rate.h"
#endif

static struct long_source_side long_sources[LONG_SOURCE_SIDES];
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
static uint8_t long_source_card_storage[LONG_SOURCE_CARD_BYTES];
static uint8_t long_source_system_storage[LONG_SOURCE_SYSTEM_BYTES];
#endif

static int long_source_side_for_slot(unsigned slot) {
    if(slot==2 || slot==3) return slot-2;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    if(slot==0) return LONG_SOURCE_SYSTEM_SIDE;
    if(slot==1) return LONG_SOURCE_CARD_SIDE;
#endif
    return -1;
}

static unsigned long_source_slot_for_side(unsigned side) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    if(side==LONG_SOURCE_SYSTEM_SIDE) return 0;
    if(side==LONG_SOURCE_CARD_SIDE) return 1;
#endif
    return side+2;
}

#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
static unsigned long_source_aram_bytes(unsigned side) {
    if(side==LONG_SOURCE_SYSTEM_SIDE) return LONG_SOURCE_SYSTEM_ARAM;
    if(side==LONG_SOURCE_CARD_SIDE) return LONG_SOURCE_CARD_ARAM;
    return LONG_SOURCE_ARAM_PER_SIDE;
}
#endif

static uint8_t *long_source_buffer(unsigned side,unsigned *capacity) {
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    if(side==LONG_SOURCE_SYSTEM_SIDE) {
        *capacity=sizeof long_source_system_storage;
        return long_source_system_storage;
    }
    if(side==LONG_SOURCE_CARD_SIDE) {
        *capacity=sizeof long_source_card_storage;
        return long_source_card_storage;
    }
#endif
    (void)side;
    *capacity=LONG_SOURCE_BYTES;
    return NULL; /* Monster sides take ownership of the individual reads. */
}

/* The SFB must already have passed dotr_sfx_bank_open. Keep its read
 * storage live until publication copies the planned ranges. */
static int long_source_plan(const struct dotr_sfx_bank *bank,unsigned side,
                            bool fixed_bank,struct long_source_plan *out) {
    if(!bank || !bank->image || !out || side>=LONG_SOURCE_SIDES) return EINVAL;
    struct long_source_plan plan={0};
    unsigned capacity;
    long_source_buffer(side,&capacity);
    unsigned limit=LONG_SOURCE_MONSTER_SAMPLES;
    unsigned count=bank->cues;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    const bool system=side==LONG_SOURCE_SYSTEM_SIDE;
    const bool card=side==LONG_SOURCE_CARD_SIDE;
    if(system) {
        limit=LONG_SOURCE_SAMPLES;
        count=fixed_bank ? limit : 0;
    }
    if(card) count=fixed_bank ? 1 : 0;
#else
    (void)fixed_bank;
#endif
    for(unsigned i=0;i<count;i++) {
        unsigned cue=i;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        if(system) cue=0x22+i;
        if(card) cue=DOTR_CARD_LONG_CUE;
#endif
        struct dotr_sfx_cue sample;
        if(!dotr_sfx_bank_cue(bank,cue,&sample)) return EINVAL;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        const unsigned system_frames[]={87920,87920,87640,87752};
        if(system && (sample.frames!=system_frames[i] || sample.policy[3]!=0x20))
            return EINVAL;
        if(card && (sample.frames!=DOTR_CARD_LONG_FRAMES || sample.policy[3]!=0x10))
            return EINVAL;
#endif
        if(sample.frames<=LONG_SOURCE_LAST_NATIVE_FRAME) continue;
        if(sample.loop_start!=UINT32_MAX) return ENOTSUP;
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
        unsigned copies=sample.policy[3]>>4;
        if(!copies || (sample.policy[3]&15)) return ENOTSUP;
        uint32_t hz=(dotr_voice_pitch(sample.policy[5],sample.policy[4]&127)*48000u+2048u)/4096u;
        if((system || card) && hz!=11016) return EINVAL;
        struct dotr_sfx_ring_rate rate;
        if(!dotr_sfx_ring_rate_plan(hz,STAGE_REPLACEMENT_MS,&rate)) return ENOTSUP;
        unsigned key=0;
        while(key<plan.keys && (plan.ring[key].sample!=sample.sample ||
                                 plan.ring[key].frames!=rate.frames)) ++key;
        if(key==plan.keys) {
            if(plan.keys==LONG_SOURCE_RINGS_PER_SIDE) return ENOSPC;
            plan.ring[key].sample=sample.sample;
            plan.ring[key].frames=rate.frames;
            plan.ring[key].copies=1; /* Disjoint incoming replacement. */
            ++plan.keys;
        }
        plan.ring[key].copies+=copies;
#endif
        bool known=false;
        for(unsigned i=0;i<plan.count;i++) {
            if(plan.entry[i].sample==sample.sample) {
                known=true;
                break;
            }
        }
        if(known) continue;
        if(plan.count==limit || sample.bytes>capacity-plan.bytes)
            return ENOSPC;
        plan.entry[plan.count++]=(struct long_source_entry){
            .adpcm=sample.adpcm,.frames=sample.frames,.sample=sample.sample
        };
        plan.bytes+=sample.bytes;
    }
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    unsigned rings=0, bytes=0;
    for(unsigned i=0;i<plan.keys;i++) {
        rings+=plan.ring[i].copies;
        bytes+=2*plan.ring[i].frames*plan.ring[i].copies;
    }
    unsigned max_rings=system ? LONG_SOURCE_RINGS_PER_SIDE : LONG_SOURCE_MONSTER_RINGS;
    if(rings>max_rings || bytes>long_source_aram_bytes(side)) return ENOSPC;
    plan.ring_bytes=bytes;
#endif
    *out=plan;
    return 0;
}

/* Called with IRQs masked. Existing leases keep their immutable bytes
 * when the owner closes admission. Closing is idempotent. */
static bool long_source_idle(const struct long_source_side *bank) {
    for(unsigned ring=0;ring<LONG_SOURCE_RINGS;ring++)
        if(bank->owners[ring]) return false;
    return true;
}

static int long_source_freeze(unsigned side) {
    if(side>=LONG_SOURCE_SIDES) return EINVAL;
    struct long_source_side *bank=&long_sources[side];
    irq_mask_t irq=irq_disable();
    bank->accepting=false;
    bool idle=long_source_idle(bank);
    irq_restore(irq);
    return idle ? 0 : EBUSY;
}

/* Only the game thread retires a frozen, idle monster side. No pin can
 * be admitted while accepting is false. Never reset the generation. */
static void long_source_drop_waves(unsigned side) {
    struct long_source_plan *old=&long_sources[side].bank;
    for(unsigned i=0;i<old->count;i++) free((void *)old->entry[i].adpcm);
    *old=(struct long_source_plan){0};
}

/* The game thread alone installs and resumes sides. Before install,
 * close admission and join all leases. The worker cannot enter while
 * accepting is false, so copying the payload needs no IRQ exclusion.
 * Use an empty plan to retire a side after joining its leases. */
static int long_source_install(unsigned side,const struct long_source_plan *plan,
                               uint32_t *generation,const uint8_t **waves,unsigned samples) {
    if(side>=LONG_SOURCE_SIDES || !plan || !generation ||
       plan->count>LONG_SOURCE_SAMPLES) return EINVAL;
    unsigned capacity;
    uint8_t *storage=long_source_buffer(side,&capacity);
    if(plan->bytes>capacity) return EINVAL;
    unsigned size=0;
    for(unsigned i=0;i<plan->count;i++) {
        const struct long_source_entry *source=&plan->entry[i];
        size_t bytes=source->frames/2u;
        if(!source->adpcm || source->frames<=LONG_SOURCE_LAST_NATIVE_FRAME ||
           (source->frames&1u) || bytes>capacity-size)
            return EINVAL;
        if(!storage && (!waves || source->sample>=samples ||
                        waves[source->sample]!=source->adpcm)) return EINVAL;
        size+=bytes;
    }
    if(size!=plan->bytes) return EINVAL;
    struct long_source_side *bank=&long_sources[side];
    irq_mask_t irq=irq_disable();
    bool idle=!bank->accepting && long_source_idle(bank);
    irq_restore(irq);
    if(!idle) return EBUSY;
    if(bank->generation==UINT32_MAX) return EOVERFLOW;
    struct long_source_plan copy=*plan;
    if(!storage) long_source_drop_waves(side);
    unsigned offset=0;
    for(unsigned i=0;i<copy.count;i++) {
        if(!storage) {
            /* One unique entry per sample; all disc requests have retired.
             * The final transfer cleanup frees only unclaimed allocations. */
            waves[copy.entry[i].sample]=NULL;
            continue;
        }
        size_t bytes=copy.entry[i].frames/2u;
        memcpy(storage+offset,plan->entry[i].adpcm,bytes);
        copy.entry[i].adpcm=storage+offset;
        offset+=bytes;
    }
    irq=irq_disable();
    bank->bank=copy;
    *generation=++bank->generation;
    bank->accepting=copy.count!=0;
    irq_restore(irq);
    return 0;
}

/* Re-publish an intact old CPU source after a refused bank replacement.
 * An installed successor has a fresh generation and cannot be resumed
 * using the predecessor's receipt. */
static int long_source_resume(unsigned side,uint32_t generation) {
    if(side>=LONG_SOURCE_SIDES || !generation) return EINVAL;
    struct long_source_side *bank=&long_sources[side];
    irq_mask_t irq=irq_disable();
    int error=bank->generation==generation ? 0 : ESTALE;
    if(!error) bank->accepting=bank->bank.count!=0;
    irq_restore(irq);
    return error;
}

static int long_source_pin(unsigned side,uint32_t generation,unsigned sample,
                           unsigned ring,struct long_source_lease *out) {
    if(side>=LONG_SOURCE_SIDES || ring>=LONG_SOURCE_RINGS || !generation || !out)
        return EINVAL;
    struct long_source_side *bank=&long_sources[side];
    irq_mask_t irq=irq_disable();
    int error=ESTALE;
    if(generation==bank->generation) {
        error=EBUSY;
        bool available=true;
        for(unsigned i=0;i<LONG_SOURCE_SIDES;i++) {
            if(long_sources[i].owners[ring]) { available=false; break; }
        }
        if(bank->accepting && available) {
            error=ENOENT;
            for(unsigned i=0;i<bank->bank.count;i++) {
                const struct long_source_entry *source=&bank->bank.entry[i];
                if(source->sample!=sample) continue;
                if(bank->serial==UINT32_MAX) { error=EOVERFLOW; break; }
                uint32_t serial=++bank->serial;
                bank->owners[ring]=serial;
                *out=(struct long_source_lease){
                    .source=*source,.generation=generation,.serial=serial,
                    .side=side,.ring=ring
                };
                error=0;
                break;
            }
        }
    }
    irq_restore(irq);
    return error;
}

/* Release only when the exact ring has left CPU decode use. A late or
 * duplicate result must not release another admission to that ring. */
static int long_source_unpin(const struct long_source_lease *lease) {
    if(!lease || lease->side>=LONG_SOURCE_SIDES || lease->ring>=LONG_SOURCE_RINGS ||
       !lease->serial || !lease->generation) return EINVAL;
    struct long_source_side *bank=&long_sources[lease->side];
    irq_mask_t irq=irq_disable();
    int error=ESTALE;
    if(lease->generation==bank->generation && bank->owners[lease->ring]==lease->serial) {
        bank->owners[lease->ring]=0;
        error=0;
    }
    irq_restore(irq);
    return error;
}
