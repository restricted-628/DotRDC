/* Native replacement for the disc -> IOP staging -> sound RAM bank worker.
 * Only the validated payload enters wave RAM; CPU metadata stays resident. */
#include <dc/sound/sound.h>
#include <dc/spu.h>
#include <stdlib.h>
#include <string.h>
#include "dreamcast/sfx_bank.h"
#include "dreamcast/sfx_device.h"
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
#include "kos_sfx_cloud.inc"
#endif

struct bank {
    struct dotr_device_sample *cues;
    unsigned count,base,member;
    int group,lent,published;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    int unknown_loan;
#endif
};
static struct bank slots[4];
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
/* Largest aligned monster payload in the current authored inventory.
 * Assign one arena per side and keep it reserved across bank changes. */
enum { MONSTER_ARENA_BYTES=174816 };
static uint32_t monster_arena[2];
#endif
static struct {
    int active;
    unsigned slot,bytes;
    struct dotr_sfx_read read;
    struct bank bank;
    spu_transfer_request_t *dma;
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
    for(unsigned i=0;i<4;i++) discard(&slots[i]);
    return 1;
}

int dotr_sfx_device_ready(unsigned slot,int group) {
    return !transfer.active && slot<4 && slots[slot].published && slots[slot].group==group;
}

int dotr_sfx_device_sample(unsigned slot,int group,unsigned cue,struct dotr_device_sample *out) {
    if(!out || !dotr_sfx_device_ready(slot,group) || cue>=slots[slot].count) return 0;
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
    bank->published=1;
    return 1;
}

int dotr_sfx_device_begin(unsigned slot,int group,unsigned member) {
    if(transfer.active || slot>=4) return 0;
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
    return 1;
}

static int upload(void) {
    struct dotr_sfx_read *r=&transfer.read;
    struct bank *b=&transfer.bank, *old=&slots[transfer.slot];
    /* bank_open checked every table entry and its exact aligned range. */
    unsigned start=(32+8*r->bank.cues+16*r->bank.samples+31)&~31u;
    transfer.bytes=r->bytes-start;
    b->count=r->bank.cues;
    b->cues=calloc(b->count,sizeof *b->cues);
    if(!b->cues) return 0;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    if(transfer.slot>=2) {
        unsigned side=transfer.slot-2;
        if(transfer.bytes>MONSTER_ARENA_BYTES) return 0;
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
        b->cues[i].address=b->base+(unsigned)(c.adpcm-(r->storage+start));
        b->cues[i].frames=c.frames;
        b->cues[i].loop_start=c.loop_start;
        memcpy(b->cues[i].policy,c.policy,6);
    }
    if(spu_memload_async(b->base,r->storage+start,transfer.bytes,
                         SPU_TRANSFER_DMA,5000,NULL,NULL,&transfer.dma)<0) return 0;
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
    /* Once admitted, even a failed DMA can overwrite this view. */
    if(b->base==old->base) discard(old);
#endif
    return 1;
}

int dotr_sfx_device_poll(void) {
    int ok=0;
    if(!transfer.active) return -1;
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
    if(ok) {
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
        if(transfer.slot==0) cloud_publish(&transfer.read.bank,transfer.bank.group);
#endif
        discard(&slots[transfer.slot]);
        transfer.bank.published=1;
        slots[transfer.slot]=transfer.bank;
    } else discard(&transfer.bank);
    dotr_sfx_read_drop(&transfer.read);
    memset(&transfer,0,sizeof transfer);
    return ok ? 1 : -1;
}
