#include "loading_draw.h"
#include "native_pvr.h"
#include "model_range.h"
#include "sha256.h"
#include <dc/cdrom.h>
#include <dc/sq.h>
#include <kos/thread.h>
#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

enum { IDLE, UNKNOWN, FEEDBACK, DISPLAY };
enum { ATLAS_BYTES = 16384 };
static const dotr_model_extent_t extent = {.logical_bytes=ATLAS_BYTES,.stored_bytes=ATLAS_BYTES,
    .sha256={0x45,0xf2,0xc1,0x25,0x38,0x69,0x13,0x0a,0x3d,0x4a,0x89,0x24,0x3b,0x38,0x15,0x9f,
             0x30,0x85,0x47,0x3b,0x63,0xc7,0xe4,0x01,0x4d,0xb4,0xc8,0x6a,0x1b,0x6b,0xe7,0x7f}};
extern int32_t SzFile_DoRequestS(void);

typedef struct {
    dotr_loading_draw_t draw;
    pvr_txr_surface_t atlas;
    pvr_render_ticket_t ticket;
    const dotr_loading_frame_t *feedback_frame;
    pvr_ptr_t scanout;
    uint32_t observed, admitted;
    int listener, state, draw_error;
} loading_room_t;
static loading_room_t *room;

static int device_error(void) { return errno ? -errno : -EIO; }

static void media_event(const cdrom_media_event_t *event,void *ctx) {
    loading_room_t *r=ctx;
    __atomic_store_n(&r->observed,event->current.sequence,__ATOMIC_RELEASE);
}

static uint32_t medium(void) { return __atomic_load_n(&room->observed,__ATOMIC_ACQUIRE); }

static int verify(const void *data,size_t n,const uint8_t expected[32]) {
    ovl_sha256_t sha;
    uint8_t digest[32];
    ovl_sha256_init(&sha);
    ovl_sha256_update(&sha,data,n);
    ovl_sha256_final(&sha,digest);
    return !memcmp(digest,expected,sizeof(digest));
}

typedef struct {
    dotr_model_reader_t reader;
    _Alignas(32) uint8_t data[ATLAS_BYTES];
} atlas_read_t;

static int read_atlas(uint32_t epoch) {
    atlas_read_t *r=memalign(32,sizeof(*r));
    if (!r) return -ENOMEM;
    memset(&r->reader,0,sizeof(r->reader));
    uint32_t generation;
    int rc=dotr_model_begin(&r->reader,"UI/LOADING.PVR",ATLAS_BYTES,&extent,
                            r->data,sizeof(r->data),verify,&generation);
    if (rc<0) { free(r); return rc; }
    while ((rc=dotr_model_poll(&r->reader,generation))==-EAGAIN) {
        if (medium()!=epoch) dotr_model_cancel(&r->reader,generation);
        SzFile_DoRequestS();
        thd_pass();
    }
    const void *data;
    size_t n;
    if (!rc) rc=dotr_model_acquire(&r->reader,generation,&data,&n);
    if (!rc) {
        if (medium()!=epoch) rc=-ESTALE;
        else if (n!=ATLAS_BYTES) rc=-EBADMSG;
        else if (pvr_txr_surface_alloc(&room->atlas,128,64,PVR_TXR_SURFACE_ARGB1555,
                                       PVR_TXR_SURFACE_TWIDDLED,false)<0) rc=device_error();
        else if (!sq_lock(room->atlas.vram)) rc=device_error();
        else {
            if (pvr_txr_surface_upload_part(&room->atlas,0,data,n,PVR_TXR_TRANSFER_SQ)<0) rc=device_error();
            sq_wait();
            sq_unlock();
        }
        int released=dotr_model_release(&r->reader,generation);
        if (!rc) rc=released;
    } else {
        dotr_model_discard(&r->reader,generation);
    }
    free(r);
    if (medium()!=epoch) rc=-ESTALE;
    if (rc<0 && room->atlas.vram) pvr_txr_surface_release(&room->atlas);
    return rc;
}

static int prepare(bool atlas,pvr_ptr_t scanout) {
    if (!room) {
        loading_room_t *r=memalign(32,sizeof(*r));
        if (!r) return -ENOMEM;
        memset(r,0,sizeof(*r));
        r->listener=cdrom_media_event_handler_add(media_event,r);
        if (r->listener<0) { int rc=device_error(); free(r); return rc; }
        r->scanout=scanout;
        room=r;
        dotr_loading_draw_init(&r->draw,scanout,NULL);
    }
    if (scanout!=room->scanout) return -EBUSY;
    uint32_t epoch=medium();
    if (epoch!=room->admitted && room->atlas.vram) pvr_txr_surface_release(&room->atlas);
    if (atlas && !room->atlas.vram) {
        int rc=read_atlas(epoch);
        if (rc<0) return rc;
        dotr_loading_draw_init(&room->draw,scanout,room->atlas.vram);
    }
    room->admitted=epoch;
    return 0;
}

int dotr_loading_room_retire(void) {
    if (!room || room->state==IDLE) return 0;
    if (room->state==UNKNOWN) return -EBUSY;
    pvr_render_stage_t stage;
    if (pvr_render_ticket_get_stage(&room->ticket,&stage)<0) return device_error();
    if (stage<PVR_RENDER_STAGE_COMPLETE) return -EAGAIN;
    room->state=IDLE;
    return 0;
}

static int issue(const dotr_loading_frame_t *f,bool offscreen,bool copy,pvr_render_ticket_t *display) {
    if (pvr_wait_ready()<0) return device_error();
    if (f->layer.draw_atlas && room->admitted!=medium()) return -ESTALE;
    dotr_pvr_prepare_ordered();
    if (offscreen) {
        if (pvr_scene_begin_rtt(room->scanout,640,448,1024)<0) return device_error();
    } else pvr_scene_begin();
    room->state=UNKNOWN;
    int rc=0;
    if (offscreen) {
        const pvr_background_plane_t bg={.depth=0.00001f,
            .vertices={{0,0,0.00001f,0},{1280,0,0.00001f,0},{0,896,0.00001f,0}}};
        if (pvr_scene_set_background_plane(&bg)<0) rc=device_error();
    }
    if (dotr_pvr_enter_ordered_pass()<0) return device_error();
    if (!rc) {
        if (pvr_list_begin(PVR_LIST_TR_POLY)<0) rc=device_error();
        else {
            rc=copy ? dotr_loading_draw_feedback(&room->draw,f)
                    : dotr_loading_draw_base(&room->draw,f,offscreen?0:16);
            if (pvr_list_finish()<0 && !rc) rc=device_error();
        }
    }
    pvr_render_ticket_t t={0};
    if (pvr_scene_finish_tracked(&t)<0) return device_error();
    if (!t.id || !!t.to_texture!=offscreen || t.target!=(offscreen?room->scanout:NULL) ||
        (offscreen && (t.width!=640 || t.height!=448 || t.stride!=1024))) return -EIO;
    room->ticket=t;
    room->state=offscreen?FEEDBACK:DISPLAY;
    room->draw_error=rc==-ETIMEDOUT?-EIO:rc;
    if (!offscreen) *display=t;
    return room->draw_error;
}

int dotr_loading_room_present(const dotr_loading_frame_t *f,pvr_ptr_t scanout,pvr_render_ticket_t *out) {
    if (!f || !scanout || !out) return -EINVAL;
    bool resume=room && room->state==FEEDBACK;
    bool feedback=dotr_loading_has_feedback(f);
    int rc;
    if (resume) {
        if (room->feedback_frame!=f || room->scanout!=scanout) return -EBUSY;
    } else {
        rc=dotr_loading_room_retire();
        if (rc<0) return rc;
        rc=prepare(f->layer.draw_atlas,scanout);
        if (rc<0) return rc;
        if (feedback) {
            room->feedback_frame=f;
            rc=issue(f,true,false,out);
            if (rc<0) return rc;
        }
    }
    if (feedback) {
        if (pvr_render_ticket_wait(&room->ticket,PVR_RENDER_STAGE_COMPLETE,5000)<0) return device_error();
        room->state=IDLE;
        if (room->draw_error) return room->draw_error;
    }
    rc=issue(f,false,feedback,out);
    if (rc<0) return rc;
    if (pvr_render_ticket_wait(out,PVR_RENDER_STAGE_DISPLAYED,5000)<0) return device_error();
    return dotr_loading_room_retire();
}

int dotr_loading_room_close(void) {
    if (!room) return 0;
    int rc=dotr_loading_room_retire();
    if (rc<0) return rc;
    if (cdrom_media_event_handler_remove(room->listener)<0) return device_error();
    if (room->atlas.vram) pvr_txr_surface_release(&room->atlas);
    free(room);
    room=NULL;
    return 0;
}
