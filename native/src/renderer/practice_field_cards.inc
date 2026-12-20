#include "field_card_assets.h"
/* Bounded slot metadata; VRAM grows to the scene's observed card count.
 * A picture stays pinned until every submitted render sampling it retires. */
#define PRACTICE_FIELD_CARD_SLOTS 22u
static pvr_poly_hdr_t practice_field_card_headers[PRACTICE_FIELD_CARD_SLOTS];
static pvr_poly_hdr_t practice_field_card_ghost_headers[PRACTICE_FIELD_CARD_SLOTS];
static pvr_txr_residency_t practice_field_cards;
static pvr_txr_residency_slot_t practice_field_card_slots[PRACTICE_FIELD_CARD_SLOTS];
static pvr_txr_surface_t practice_field_card_surfaces[PRACTICE_FIELD_CARD_SLOTS];
static pvr_txr_residency_handle_t practice_field_card_handles[FIELD_CARD_COUNT];
static bool practice_field_card_live[FIELD_CARD_COUNT];
static unsigned practice_field_card_capacity;
static bool practice_field_cards_init(void) {
    memset(practice_field_card_live,0,sizeof(practice_field_card_live));
    practice_field_card_capacity=0;return true;
}
static bool practice_field_card_need(bool *needed,unsigned card) {
    if(card==CARD_NONE)return true;
    for(unsigned i=0;i<FIELD_CARD_COUNT;++i)if(field_cards[i].card==card) {needed[i]=true;return true;}
    errno=EINVAL;return false;
}
static void practice_field_cards_unpin(void) {
    for(unsigned i=0;i<FIELD_CARD_COUNT;++i)if(practice_field_card_live[i]) {
        if(pvr_txr_residency_unpin(&practice_field_cards,practice_field_card_handles[i])<0)arch_panic("DOTR field card unpin failed");
        practice_field_card_live[i]=false;
    }
}
static void practice_field_cards_release(void) {
    /* Scene retirement is the caller's responsibility. */
    practice_field_cards_unpin();
    if(practice_field_card_capacity&&pvr_txr_residency_destroy(&practice_field_cards)<0)arch_panic("DOTR field card cache still owned");
    practice_field_card_capacity=0;
}
static bool practice_field_cards_prepare(const unsigned warm_hand[5]) {
    const tutorial_state_t *t=tutorial_state();
    bool needed[FIELD_CARD_COUNT]={0},loading[FIELD_CARD_COUNT]={0};
    pvr_txr_surface_t *surfaces[FIELD_CARD_COUNT]={0};
    for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<11;++slot) {
        const tutorial_unit_t *u=&t->units[side][slot];
        if(!slot&&(!t->live||tutorial_has_model(u->card)))continue;
        if(slot>=6&&u->card==683)continue;
        if(u->active&&u->visible&&!practice_field_card_need(needed,u->card))return false;
    }
    if(warm_hand)for(unsigned h=0;h<5;++h)
        for(unsigned i=0;i<FIELD_CARD_COUNT;++i)
            if(field_cards[i].card==warm_hand[h]) {needed[i]=true;break;}
    if(!memcmp(needed,practice_field_card_live,sizeof(needed)))return true;
    unsigned count=0;for(unsigned i=0;i<FIELD_CARD_COUNT;++i)count+=needed[i];
    if(count>PRACTICE_FIELD_CARD_SLOTS) {errno=EOVERFLOW;return false;}
    const unsigned capacity=t->live?PRACTICE_FIELD_CARD_SLOTS:count;
    if(last_render.id!=PVR_RENDER_ID_INVALID&&pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return false;
    practice_field_cards_unpin();
    if(capacity>practice_field_card_capacity) {
        /* Grow at a retired scene boundary, releasing the old reservation
         * first. Reload the pinned set after growth; never overlap two pools.
         * Capacity is a scene high-water mark, avoiding churn on removals. */
        practice_field_cards_release();
        pvr_txr_surface_t prototype;
        if(pvr_txr_surface_init(&prototype,FIELD_CARD_WIDTH,FIELD_CARD_HEIGHT,PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0||
           pvr_txr_residency_init(&practice_field_cards,practice_field_card_slots,practice_field_card_surfaces,capacity,&prototype)<0)return false;
        practice_field_card_capacity=capacity;
    }
    /* Pin every ready member before reserving misses, so LRU cannot evict a
     * needed ready member encountered later in catalog order. */
    for(unsigned i=0;i<FIELD_CARD_COUNT;++i)if(needed[i]) {
        if(pvr_txr_residency_acquire(&practice_field_cards,i,&practice_field_card_handles[i],&surfaces[i])==0)practice_field_card_live[i]=true;
        else if(errno!=ENOENT)goto failed;
    }
    texture_read_t jobs[PRACTICE_FIELD_CARD_SLOTS];size_t job_count=0;
    for(unsigned i=0;i<FIELD_CARD_COUNT;++i)if(needed[i]&&!practice_field_card_live[i]) {
        if(pvr_txr_residency_reserve(&practice_field_cards,i,&practice_field_card_handles[i],&surfaces[i])<0)goto failed;
        loading[i]=true;
        jobs[job_count++]=(texture_read_t){.path=field_cards[i].path,.bytes=surfaces[i]->byte_size,.crc=field_cards[i].crc,.destination=surfaces[i]->vram};
    }
    /* This loader returns only after request destruction, including failures.
     * An unretired DMA is fatal inside the loader and retains its destinations. */
    if(!load_direct_batch(jobs,job_count))goto failed;
    for(unsigned i=0;i<FIELD_CARD_COUNT;++i)if(needed[i]) {
        if(loading[i]) {
            if(pvr_txr_residency_publish(&practice_field_cards,practice_field_card_handles[i])<0)goto failed;
            loading[i]=false;practice_field_card_live[i]=true;
        }
        /* One opaque/cutout world surface: depth writes keep models in
         * front and terrain behind, independent of TA list submission order. */
        pvr_txr_surface_t *s=surfaces[i];
        size_t slot=practice_field_card_handles[i].slot;
        texture_header(&practice_field_card_headers[slot],PVR_LIST_PT_POLY,s->vram,pvr_txr_surface_pvr_format(s),s->width,s->height);
        texture_header(&practice_field_card_ghost_headers[slot],PVR_LIST_TR_POLY,s->vram,pvr_txr_surface_pvr_format(s),s->width,s->height);
    }
    pvr_txr_residency_status_t status;
    if(pvr_txr_residency_get_status(&practice_field_cards,&status)<0)goto failed;
    printf("DOTR FIELD CARD RESIDENCY pinned=%lu uploads=%lu evictions=%llu free_vram=%lu\n",(unsigned long)status.pinned_slots,(unsigned long)job_count,(unsigned long long)status.evictions,(unsigned long)pvr_mem_available());
    return true;
failed:
    for(unsigned i=0;i<FIELD_CARD_COUNT;++i)if(loading[i])
        if(pvr_txr_residency_abort(&practice_field_cards,practice_field_card_handles[i])<0)arch_panic("DOTR field card abort failed");
    practice_field_cards_unpin();return false;
}
