#include "battle_pool.h"

/* One synchronous controller, one shot of its first visible actor. The
 * selector has already excluded mixed pool cohorts. This scope only
 * borrows the held actors during capture, never on a prepare retry. */
typedef struct {
    dotr_practice_shot_source_t source;
    const dotr_practice_actor_frame_t *actors;
    uint8_t fades[2*(sizeof(pvr_poly_hdr_t)+4*sizeof(pvr_vertex_t))];
    dotr_field_packet_buffer_t tail;
    dotr_flare_fan_t fan;
    dotr_flare_capture_t capture;
    bool mesh;
    dotr_practice_world_frame_t *frame;
    unsigned count;
    dotr_practice_tint_t *matte;
} world_flare_t;

static int world_shot_record(void *context, const dotr_model_shot_key_t *key) {
    world_flare_t *scope=context;
    const dotr_battle_frame_t *held=scope->actors->battle;
    if(!held || !key) return -ESTALE;
    for(unsigned side=0;side<2;++side) {
        if(!held->views[side] || held->views[side]->slot!=key->slot) continue;
        scope->source.model=scope->actors->sampled[side];
        if(!held->actor_leases[side] || !scope->source.model) return -ESTALE;
        int rc=dotr_practice_shot_record(&scope->source,key);
        return rc || scope->mesh ? rc : dotr_battle_pool_flare_tail(&scope->tail);
    }
    return -ESTALE;
}

extern int SzEffect_ModelShotTexture2(int,int,int,int);

static int world_mask(void *context,const pvr_txr_surface_t **result) {
    world_flare_t *scope=context;
    int rc=dotr_practice_tint_mask(scope->matte,&scope->source.shot->image);
    if(!rc) *result=&scope->matte->target;
    return rc;
}

static dotr_practice_model_shot_t *world_shot_at(dotr_practice_world_frame_t *frame,unsigned index) {
    return index ? &frame->extra[index-1] : &frame->shot;
}

static int world_shots_retire(dotr_practice_world_frame_t *frame,bool close) {
    for(unsigned i=0;i<DOTR_WORLD_SHOTS;++i) {
        dotr_practice_model_shot_t *shot=world_shot_at(frame,i);
        if(i && !shot->key.serial && !close) continue;
        if(frame->matte[i].bytes || close) {
            int rc=dotr_practice_tint_retire(&frame->matte[i],close);
            if(rc) return rc;
        }
        int rc=dotr_practice_shot_retire(shot,close);
        if(rc) return rc;
    }
    return 0;
}

extern void SzEffect_ModelShotTextureWithFunc(int,int,int,int,int);
static int world_mesh_capture(void *context,int unit,unsigned filter,dotr_battle_crop_t *result) {
    world_flare_t *scope=context;
    if(scope->count==DOTR_WORLD_SHOTS) return -ENOSPC;
    /* Suballocate from this bank's unused coverage lane. Reuse the
     * render scratch only after each prior target has completed. */
    dotr_field_packet_buffer_t *remaining=&scope->source.coverage;
    if(scope->count) {
        const dotr_practice_tint_t *last=&scope->source.shot->image;
        if(last->bytes>remaining->capacity || last->post_bytes>remaining->capacity-last->bytes)
            return -ENOSPC;
        size_t used=last->bytes+last->post_bytes;
        remaining->packets=(uint8_t *)remaining->packets+used;
        remaining->capacity-=used;
    }
    scope->source.shot=world_shot_at(scope->frame,scope->count);
    scope->matte=&scope->frame->matte[scope->count++];
    dotr_model_shot_key_t key={0};
    if(unit==-1)
        SzEffect_ModelShotTextureWithFunc(filter,(int)(uintptr_t)&key,(int)(uintptr_t)&key.filter,0,0);
    else if(!SzEffect_ModelShotTexture2(unit,filter,(int)(uintptr_t)&key,(int)(uintptr_t)&key.filter))
        return -ESTALE;
    dotr_practice_model_shot_t *shot=scope->source.shot;
    if(!key.serial || memcmp(&key,&shot->key,sizeof key)) return -ESTALE;
    dotr_practice_tint_t *img=&shot->image;
    if(img->bytes) {
        if(img->bytes>remaining->capacity) return -ENOSPC;
        void *post=(uint8_t *)remaining->packets+img->bytes;
        img->post=post;
        *result=(dotr_battle_crop_t){&img->target,img->x,img->y,img->width,img->height,
            .shift_x=img->shift_x,.shift_y=img->shift_y,
            .prepare_mask=world_mask,.post=post,.post_capacity=remaining->capacity-img->bytes,
            .post_bytes=&img->post_bytes};
    }
    return 0;
}

static int world_flare_begin(world_flare_t *scope, dotr_practice_world_frame_t *frame,
    const dotr_practice_frame_buffers_t *buffers, dotr_practice_model_work_t *work) {
    if(!frame->battle || !frame->actors.battle || frame->shot.key.serial) return -ESTALE;
    scope->actors=&frame->actors;
    scope->tail=(dotr_field_packet_buffer_t){scope->fades,sizeof scope->fades,0};
    /* A submitted highlight occupies one coverage lane apiece. Only
     * borrow unused lanes, never the preview or any future card range. */
    unsigned used=frame->actors.count;
    if(used>=DOTR_PRACTICE_ACTOR_TINTS) return -ENOSPC;
    dotr_practice_frame_buffer_t coverage=buffers->actor_coverage[used];
    dotr_practice_frame_buffer_t color=used ? buffers->tint : buffers->actor_coverage[1];
    scope->frame=frame;
    scope->count=0;
    scope->source=(dotr_practice_shot_source_t){
        .shot=&frame->shot,.work=work,
        .coverage={coverage.packets,coverage.capacity,0},
        .color={color.packets,color.capacity,0},
    };
    dotr_model_shot_sink_t sink={scope,world_shot_record};
    return dotr_flare_begin(&scope->capture,&scope->fan,1,&sink);
}
