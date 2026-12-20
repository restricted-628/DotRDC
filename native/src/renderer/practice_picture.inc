/* Fixed VRAM slots from the existing KOS build. A picture stays pinned until
 * every submitted render that can sample its header has completed. */
#define PRACTICE_PICTURE_SLOTS 6u
#define REWARD_PICTURE_SLOTS 16u
static pvr_txr_residency_t practice_pictures;
static pvr_txr_residency_slot_t practice_picture_slots[REWARD_PICTURE_SLOTS];
static pvr_txr_surface_t practice_picture_surfaces[REWARD_PICTURE_SLOTS];
static pvr_poly_hdr_t practice_picture_headers[REWARD_PICTURE_SLOTS];
static pvr_txr_residency_handle_t practice_picture_handles[TUTORIAL_PICTURE_COUNT];
static bool practice_picture_live[TUTORIAL_PICTURE_COUNT];
static bool practice_reward_pictures,practice_reward_attempted;
static unsigned practice_picture_capacity;
static pvr_poly_hdr_t *practice_picture_header(unsigned picture) {
    assert(practice_picture_live[picture]);
    return &practice_picture_headers[practice_picture_handles[picture].slot];
}
static bool practice_pictures_open(unsigned slots) {
    pvr_txr_surface_t prototype;
    /* One logical128x128 image in an independent repeated-color VQ palette.
     * Hardware256x256, identical normalized UVs, point filtering. */
    if(pvr_txr_surface_init(&prototype,256,256,PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_VQ,false)<0)return false;
    memset(practice_picture_live,0,sizeof(practice_picture_live));
    if(pvr_txr_residency_init(&practice_pictures,practice_picture_slots,practice_picture_surfaces,slots,&prototype)<0)return false;
    practice_picture_capacity=slots;return true;
}
static bool practice_pictures_init(void) {
    practice_reward_pictures=practice_reward_attempted=false;
    return practice_pictures_open(PRACTICE_PICTURE_SLOTS);
}
static bool practice_picture_need(bool *needed,unsigned card) {
    if(card==CARD_NONE)return true;
    for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)if(tutorial_pictures[i].card==card) {needed[i]=true;return true;}
    errno=EINVAL;return false;
}
static void practice_pictures_unpin(void) {
    for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)if(practice_picture_live[i]) {
        if(pvr_txr_residency_unpin(&practice_pictures,practice_picture_handles[i])<0)arch_panic("DOTR picture unpin failed");
        practice_picture_live[i]=false;
    }
}
static void practice_pictures_release(void) {
    /* Scene retirement is the caller's responsibility. */
    practice_pictures_unpin();
    if(pvr_txr_residency_destroy(&practice_pictures)<0)arch_panic("DOTR picture cache still owned");
}
static bool practice_pictures_prepare(const unsigned warm_hand[5]) {
    const tutorial_state_t *t=tutorial_state();duel_ui_state_t v=duel_ui_state();
    bool needed[TUTORIAL_PICTURE_COUNT]={0},loading[TUTORIAL_PICTURE_COUNT]={0};
    pvr_txr_surface_t *surfaces[TUTORIAL_PICTURE_COUNT]={0};
    bool reels=t->result_acknowledged&&t->rank_cursor==t->rank_count&&t->reward_count&&t->reward_stopped<3;
    if(reels&&!practice_reward_attempted) {
        if(last_render.id!=PVR_RENDER_ID_INVALID&&pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return false;
        practice_reward_attempted=true;
        practice_pictures_release();
        practice_reward_pictures=practice_pictures_open(REWARD_PICTURE_SLOTS);
        if(!practice_reward_pictures&&!practice_pictures_open(PRACTICE_PICTURE_SLOTS))return false;
    }
    if(reels&&practice_reward_pictures) {
        for(unsigned i=0;i<t->reward_count;++i)
            if(t->reward_pool[i]!=820&&!practice_picture_need(needed,t->reward_pool[i]))return false;
    } else if(t->result_ticks) {
        if(t->result_acknowledged&&t->rank_cursor<t->rank_count&&
           !practice_picture_need(needed,t->rank_changes[t->rank_cursor]&0x3fff))return false;
    } else {
    if(!v.hidden&&!practice_picture_need(needed,v.card))return false;
    if(v.in_hand&&!v.hidden)for(unsigned i=0;i<v.players[v.side].hand;++i)
        if(!practice_picture_need(needed,SzDuel_InqHand(v.side,i)&4095))return false;
    if(t->control==TUTORIAL_BATTLE)for(unsigned i=0;i<2;++i)
        if(!practice_picture_need(needed,t->battle_cards[i]))return false;
    if(t->control==TUTORIAL_INFO&&!practice_picture_need(needed,t->info_card))return false;
    if(t->control==TUTORIAL_HAND_DESTROY&&!practice_picture_need(needed,t->hand_destroy_card))return false;
    if(t->hidden_card!=CARD_NONE&&!practice_picture_need(needed,t->hidden_card))return false;
    unsigned side,slot;
    if(tutorial_activation_card(t,&side,&slot)&&!practice_picture_need(needed,t->units[side][slot].card))return false;
    if(t->control==TUTORIAL_PLACE&&t->combo.preview&&t->combo.field_slot>=0&&
       !practice_picture_need(needed,t->combo.cards[0]))return false;
    if(t->control==TUTORIAL_COMBINE) {
        const tutorial_combo_t *c=&t->combo;unsigned pair=c->pair;
        if(pair<c->count-1) {
            if(!practice_picture_need(needed,pair?c->results[pair-1]:c->cards[0])||
               !practice_picture_need(needed,c->cards[pair+1])||
               !practice_picture_need(needed,c->results[pair]))return false;
        } else if(!practice_picture_need(needed,c->results[c->count-2]))return false;
    }
    }
    unsigned count=0;for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)count+=needed[i];
    if(count>practice_picture_capacity) {errno=EOVERFLOW;return false;}
    if(warm_hand)for(unsigned h=0;h<5&&count<practice_picture_capacity;++h) {
        for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)if(!needed[i]&&tutorial_pictures[i].card==warm_hand[h]) {
            needed[i]=true;++count;break;
        }
    }
    if(!memcmp(needed,practice_picture_live,sizeof(needed)))return true;
    if(last_render.id!=PVR_RENDER_ID_INVALID&&pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return false;
    practice_pictures_unpin();
    /* Pin every ready member before reserving misses, so LRU cannot evict a
     * needed ready member encountered later in catalog order. */
    for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)if(needed[i]) {
        if(pvr_txr_residency_acquire(&practice_pictures,i,&practice_picture_handles[i],&surfaces[i])==0)practice_picture_live[i]=true;
        else if(errno!=ENOENT)goto failed;
    }
    texture_read_t jobs[REWARD_PICTURE_SLOTS];size_t job_count=0;
    for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)if(needed[i]&&!practice_picture_live[i]) {
        if(pvr_txr_residency_reserve(&practice_pictures,i,&practice_picture_handles[i],&surfaces[i])<0)goto failed;
        loading[i]=true;
        jobs[job_count++]=(texture_read_t){.path=tutorial_pictures[i].path,.bytes=surfaces[i]->byte_size,.crc=tutorial_pictures[i].crc,.destination=surfaces[i]->vram};
    }
    /* This loader returns only after request destruction, including failures.
     * An unretired DMA is fatal inside the loader and retains its destinations. */
    if(!load_direct_batch(jobs,job_count))goto failed;
    for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)if(needed[i]) {
        if(loading[i]) {
            if(pvr_txr_residency_publish(&practice_pictures,practice_picture_handles[i])<0)goto failed;
            loading[i]=false;practice_picture_live[i]=true;
        }
        /* Source PRIM 0x826 has ABE clear: preserve illustration RGB even
         * where the stored palette alpha is zero. */
        pvr_poly_cxt_t picture;pvr_txr_surface_t *s=surfaces[i];
        pvr_poly_cxt_txr(&picture,PVR_LIST_TR_POLY,pvr_txr_surface_pvr_format(s),s->width,s->height,s->vram,PVR_FILTER_NONE);
        picture.gen.culling=PVR_CULLING_NONE;picture.txr.alpha=true;
        picture.depth.write=PVR_DEPTHWRITE_DISABLE;
        picture.blend.src=PVR_BLEND_ONE;picture.blend.dst=PVR_BLEND_ZERO;
        pvr_poly_compile(practice_picture_header(i),&picture);
    }
    pvr_txr_residency_status_t status;
    if(pvr_txr_residency_get_status(&practice_pictures,&status)<0)goto failed;
    printf("DOTR PICTURE RESIDENCY pinned=%lu uploads=%lu evictions=%llu free_vram=%lu\n",(unsigned long)status.pinned_slots,(unsigned long)job_count,(unsigned long long)status.evictions,(unsigned long)pvr_mem_available());
    return true;
failed:
    for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)if(loading[i])
        if(pvr_txr_residency_abort(&practice_pictures,practice_picture_handles[i])<0)arch_panic("DOTR picture abort failed");
    practice_pictures_unpin();return false;
}
