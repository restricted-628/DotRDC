#include "title_room.h"
#include "native_pvr.h"
#include "title_media.h"
#include "screen_quad.h"
#include <dc/cdrom.h>
#include <kos/thread.h>
#include <kos/timer.h>
#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

extern int32_t SzFile_DoRequestS(void);
#ifdef DOTR_DC_BGM_CHECKPOINT
#include "dreamcast/bgm.h"
extern int *g_SDValue;
#endif

static void title_yield(void) {
#ifdef DOTR_DC_BGM_CHECKPOINT
    dotr_bgm_refill_due(g_SDValue);
#endif
    thd_pass();
}

typedef struct {
    dotr_title_media_t media;
    dotr_title_draw_t draw;
    _Alignas(32) dotr_screen_fade_t fade;
    uint32_t observed, admitted;
    int listener;
    bool open, issuing, submitted, rose_pin;
} title_room_t;
static title_room_t *room;

static int device_error(void) { return errno ? -errno : -EIO; }

static void media_event(const cdrom_media_event_t *event,void *ctx) {
    title_room_t *r=ctx;
    __atomic_store_n(&r->observed,event->current.sequence,__ATOMIC_RELEASE);
}

static uint32_t medium(void) { return __atomic_load_n(&room->observed,__ATOMIC_ACQUIRE); }

static int open_room(void) {
    if (room) return 0;
    title_room_t *r=memalign(32,sizeof(*r));
    if (!r) return -ENOMEM;
    memset(r,0,sizeof(*r));
    r->listener=cdrom_media_event_handler_add(media_event,r);
    if (r->listener<0) {int status=device_error();free(r);return status;}
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
    c.gen.culling=PVR_CULLING_NONE;
    c.gen.fog_type=PVR_FOG_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_ALWAYS;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.blend.src=PVR_BLEND_SRCALPHA;
    c.blend.dst=PVR_BLEND_INVSRCALPHA;
    dotr_prepare_screen_fade(&r->fade,&c);
    room=r;
    return 0;
}

int dotr_title_room_retire(void) {
    if (!room) return 0;
    if (room->issuing) return -EBUSY;
    if (!room->submitted) return 0;
    int status=dotr_title_assets_retire(&room->media.assets);
    if (status<0) return status;
    if (room->rose_pin) {
        status=dotr_rose_layers_retire(&room->media.roses);
        if (status<0) return status;
    }
    room->submitted=room->rose_pin=false;
    return 0;
}

static int prepare_media(bool roses) {
    for (;;) {
        uint32_t current=medium();
        if (room->open && current!=room->admitted) {
            int status=dotr_title_media_close(&room->media);
            if (status==-EAGAIN) {SzFile_DoRequestS();title_yield();continue;}
            if (status<0) return status;
            room->open=false;
        }
        room->admitted=current;
        room->open=true;
        int status=dotr_title_media_poll(&room->media,current,0,roses,NULL);
        if (status==-EAGAIN) {SzFile_DoRequestS();title_yield();continue;}
        if (current!=medium()) continue;
        return status;
    }
}

static int prepare_roses(const dotr_rose_frame_t *frame) {
    int status=dotr_rose_layers_prepare(&room->media.roses,&room->media.pair,frame);
    if (status<0) return status;
    uint64_t start=timer_ms_gettime64();
    while ((status=dotr_rose_layers_poll(&room->media.roses))==-EAGAIN) {
        if (timer_ms_gettime64()-start>=5000) return -ETIMEDOUT;
        title_yield();
    }
    return status;
}

static int emit_roses(void *owner,unsigned selected) {
    return owner ? dotr_rose_layers_emit(owner,selected) : 0;
}

static int emit(const dotr_title_layer_t *layer) {
    int status=dotr_scene_hidden(layer->fades,layer->fade_count) ? 0 :
        dotr_title_draw_emit(&room->draw,emit_roses,room->rose_pin?&room->media.roses:NULL);
    for (unsigned i=0; i<layer->fade_count && !status; ++i) {
        const dotr_fade_color_t *c=&layer->fades[i];
        if (!c->opacity) continue;
        unsigned a=(c->opacity*255u+64u)>>7;
        uint32_t color=(a<<24)|((uint32_t)c->red<<16)|((uint32_t)c->green<<8)|c->blue;
        if (dotr_submit_screen_quad(&room->fade,color)<0) status=device_error();
    }
    return status;
}

int dotr_title_room_present(const dotr_title_layer_t *layer,pvr_render_ticket_t *ticket) {
    if (!layer || !ticket || layer->fade_count>2) return -EINVAL;
    *ticket=(pvr_render_ticket_t){0};
    for (unsigned i=0;i<layer->fade_count;++i)
        if (layer->fades[i].opacity>128) return -EINVAL;
    int status=open_room();
    if (!status) status=dotr_title_room_retire();
    if (status<0) return status;
    bool roses=layer->roses.visible && layer->title.menu_alpha &&
        (!layer->title.prompt_only || layer->title.menu_alpha==128) &&
        !dotr_scene_hidden(layer->fades,layer->fade_count);
    status=prepare_media(roses);
    if (status<0) return status;
    dotr_pvr_prepare_ordered();
    if (roses && (status=prepare_roses(&layer->roses))<0) return status;
    if (pvr_wait_ready()<0) return device_error();
    if (medium()!=room->admitted) return -ESTALE;
    status=dotr_title_draw_prepare(&room->draw,&room->media.assets,room->admitted,2,&layer->title);
    if (status<0) return status;
    room->issuing=true;
    if (roses) {
        status=dotr_rose_layers_pin(&room->media.roses,layer->title.menu_alpha);
        if (status<0) return status;
    }
    room->rose_pin=roses;
    pvr_scene_begin();
    if (dotr_pvr_enter_ordered_pass()<0) return device_error();
    if (pvr_list_begin(PVR_LIST_TR_POLY)<0) status=device_error();
    else {
        status=emit(layer);
        if (pvr_list_finish()<0 && !status) status=device_error();
    }
    pvr_render_ticket_t done={0};
    if (pvr_scene_finish_tracked(&done)<0) return device_error();
    if (!done.id || done.to_texture || done.target) return -EIO;
    if (dotr_title_assets_submitted(&room->media.assets,&done)<0 ||
        (roses && dotr_rose_layers_submitted(&room->media.roses,&done)<0)) return -EIO;
    room->issuing=false;
    room->submitted=true;
    *ticket=done;
    if (status<0) return status==-ETIMEDOUT ? -EIO : status;
    if (pvr_render_ticket_wait(ticket,PVR_RENDER_STAGE_DISPLAYED,5000)<0) return device_error();
    return dotr_title_room_retire();
}

int dotr_title_room_close(void) {
    if (!room) return 0;
    int status=dotr_title_room_retire();
    if (!status) status=dotr_title_media_close(&room->media);
    if (status<0) return status;
    if (cdrom_media_event_handler_remove(room->listener)<0) return device_error();
    free(room);
    room=NULL;
    return 0;
}
