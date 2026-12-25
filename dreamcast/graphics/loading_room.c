#include "loading_draw.h"
#include "native_pvr.h"
#include "vram_read.h"
#include <dc/cdrom.h>
#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

enum { IDLE, UNKNOWN, FEEDBACK, DISPLAY };
enum { ATLAS_BYTES = 16384 };

typedef struct {
    dotr_loading_draw_t draw;
    pvr_render_ticket_t ticket;
    const dotr_loading_frame_t *feedback_frame;
    pvr_ptr_t scanout, bound_atlas;
    uint32_t admitted;
    int state, draw_error;
} loading_room_t;
static loading_room_t *room;

static struct {
    pvr_txr_surface_t surface;
    dotr_vram_read_t direct;
    uint32_t observed, epoch;
    int listener, failure;
    bool listening, ready, closing;
} atlas;

static int device_error(void) { return errno ? -errno : -EIO; }

static uint32_t medium(void) { return __atomic_load_n(&atlas.observed,__ATOMIC_ACQUIRE); }

bool dotr_loading_media_epoch(uint32_t *epoch) {
    if(!atlas.listening || atlas.closing) return false;
    *epoch=medium();
    return true;
}

static void media_event(const cdrom_media_event_t *event,void *ctx) {
    (void)ctx;
    __atomic_store_n(&atlas.observed,event->current.sequence,__ATOMIC_RELEASE);
}

/* Disk build admission pins SHA-256. Read the completed device allocation
 * as aligned words and check its contents before making a sampler. */
#ifdef DOTR_TEST_ASSET_HASHES
static int verify_vram(const void *data) {
    static const uint32_t nibble[16] = {
        0x00000000,0x1db71064,0x3b6e20c8,0x26d930ac,
        0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
        0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,
        0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c,
    };
    const volatile uint32_t *words=data;
    uint32_t crc=UINT32_MAX;
    for (unsigned i=0;i<ATLAS_BYTES/sizeof(*words);++i) {
        crc^=words[i];
        for (unsigned j=0;j<8;++j)
            crc=(crc>>4)^nibble[crc&15];
    }
    return ~crc==0xbc7b75b3u ? 0 : -EBADMSG;
}
#endif

static int finish_read(int status) {
    if (status==-EAGAIN) return status;
    if (atlas.epoch!=medium()) {
        pvr_txr_surface_release(&atlas.surface);
        atlas.epoch=medium();
        return -EAGAIN;
    }
    if (status<0) {
        pvr_txr_surface_release(&atlas.surface);
        return atlas.failure=status;
    }
    atlas.ready=true;
    return 0;
}

int dotr_loading_atlas_service(bool start) {
    if (atlas.closing) return -ECANCELED;
    if (!atlas.listening) {
        if (!start) return 0;
        atlas.listener=cdrom_media_event_handler_add(media_event,NULL);
        if (atlas.listener<0) return device_error();
        atlas.listening=true;
        atlas.epoch=medium();
    }
    const uint32_t current=medium();
    const bool stale=atlas.epoch!=current;
    if (atlas.direct.request) {
        if (stale) dotr_vram_read_cancel(&atlas.direct);
#ifndef DOTR_TEST_ASSET_HASHES
        return finish_read(dotr_vram_read_poll(&atlas.direct,NULL));
#else
        return finish_read(dotr_vram_read_poll(&atlas.direct,stale?NULL:verify_vram));
#endif
    }

    if (stale) {
        const int status=dotr_loading_room_retire();
        if (status<0) return status;
        if (atlas.surface.vram) pvr_txr_surface_release(&atlas.surface);
        atlas.ready=false;
        atlas.failure=0;
        atlas.epoch=current;
    }
    if (atlas.failure || atlas.ready || !start) return atlas.failure;
    if (!atlas.surface.vram &&
        pvr_txr_surface_alloc(&atlas.surface,128,64,PVR_TXR_SURFACE_ARGB1555,
                              PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return atlas.failure=device_error();
    const int rc=dotr_vram_read_begin(&atlas.direct,"/cd/UI/LOADING.PVR",atlas.surface.vram,
                                ATLAS_BYTES,atlas.surface.capacity);
    if (!rc || rc==-EAGAIN || rc==-EBUSY) return -EAGAIN;
    return finish_read(rc);
}

static int drain_atlas(void) {
    if (!atlas.listening) return 0;
    atlas.closing=true;
    if (atlas.direct.request) {
        dotr_vram_read_cancel(&atlas.direct);
        if (dotr_vram_read_poll(&atlas.direct,NULL)==-EAGAIN) return -EAGAIN;
    }
    return 0;
}

int dotr_loading_atlas_close(void) {
    if (!atlas.listening) return 0;
    const int retired=dotr_loading_room_retire();
    if (retired<0) return retired;
    int status=drain_atlas();
    if (status<0) return status;
    if (cdrom_media_event_handler_remove(atlas.listener)<0) return device_error();
    if (atlas.surface.vram) pvr_txr_surface_release(&atlas.surface);
    memset(&atlas,0,sizeof(atlas));
    return 0;
}

static int prepare(bool use_atlas,pvr_ptr_t scanout) {
    const uint32_t current=medium();
    if (use_atlas && (!atlas.ready || atlas.epoch!=current))
        return atlas.failure ? atlas.failure : -ESTALE;
    pvr_ptr_t source=use_atlas ? atlas.surface.vram : NULL;
    if (!room) {
        loading_room_t *r=memalign(32,sizeof(*r));
        if (!r) return -ENOMEM;
        memset(r,0,sizeof(*r));
        r->scanout=scanout;
        room=r;
        dotr_loading_draw_init(&r->draw,scanout,source);
        r->bound_atlas=source;
    }
    if (room->scanout && scanout!=room->scanout) return -EBUSY;
    if (scanout!=room->scanout || source!=room->bound_atlas || (source && current!=room->admitted)) {
        room->scanout=scanout;
        dotr_loading_draw_init(&room->draw,scanout,source);
        room->bound_atlas=source;
    }
    room->admitted=current;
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
        if (pvr_scene_begin_rtt(room->scanout,640,448,DOTR_LOADING_PITCH)<0) return device_error();
    } else {
        /* Only this display pass samples the completed feedback image.
         * Direct atlas frames don't own or change the global stride. */
        if (copy) pvr_txr_set_stride(DOTR_LOADING_PITCH);
        pvr_scene_begin();
    }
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
        (offscreen && (t.width!=640 || t.height!=448 || t.stride!=DOTR_LOADING_PITCH))) return -EIO;
    room->ticket=t;
    room->state=offscreen?FEEDBACK:DISPLAY;
    room->draw_error=rc==-ETIMEDOUT?-EIO:rc;
    if (!offscreen) *display=t;
    return room->draw_error;
}

int dotr_loading_room_present(const dotr_loading_frame_t *f,pvr_ptr_t scanout,pvr_render_ticket_t *out) {
    if (!f || !out) return -EINVAL;
    bool resume=room && room->state==FEEDBACK;
    bool feedback=dotr_loading_has_feedback(f);
    if (feedback && !scanout) return -EINVAL;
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
    free(room);
    room=NULL;
    return 0;
}
