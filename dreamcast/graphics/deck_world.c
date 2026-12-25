/* Deck Edit, Trade, Custom Duel and Map Edit share the window owner and three replay banks.
 * Only prepare may advance game draw clocks. */
#include "dreamcast/deck_entry.h"
#include "gallery_bank.h"
#include "slot_room.h"
#include "editor_board.h"
#include "gallery_window.h"
#include "native_world.h"
#include "ready_texture_read.h"
#include "viewer_world.h"
#include "card_frame_io.h"
#include "card_text_io.h"
#include <arch/timer.h>
#include <dc/cdrom.h>
#include <stdlib.h>

#ifdef DOTR_TEST_ASSET_HASHES
#include "practice_gallery_crc.inc"
#else
#define gallery_native_crc32 NULL
#endif
static const uint8_t faces[][32]={
#include "deck_faces.inc"
};
enum { BANKS=DOTR_DUEL_WINDOWS_FRAMES, FACE_BYTES=8192, FACE_ROWS=699,
       INITIAL_BYTES=192*1024, PACKET_LIMIT=DOTR_VIEWER_PACKET_LIMIT };
_Static_assert(sizeof(faces)/sizeof(*faces)==(FACE_ROWS+1)/2,"deck portrait catalogue");

typedef struct {
    int first;
    unsigned refs;
    pvr_txr_surface_t surface;
    dotr_duel_panel_materials_t materials;
} portrait_t;

typedef struct {
    dotr_gallery_bank_t bank;
    dotr_editor_bank_t board;
    dotr_slot_bank_t slot;
    dotr_picture_frame_t pictures;
    portrait_t *loans[6];
    dotr_card_popups_t message;
    unsigned age;
    bool frozen,dialog_ready;
    void *packets;
    size_t bytes,capacity;
    bool open;
} frame_t;

typedef struct {
    dotr_duel_window_media_t windows;
    dotr_editor_board_t *editor;
    dotr_slot_room_t *slot;
    dotr_gallery_flight_cache_t flights;
    dotr_vram_read_t read;
    int mode, slots;
    frame_t frames[BANKS], *pending;
    uint32_t epoch;
    int fault;
    bool ready,closing;
    struct gallery_dialog *dialog;
    portrait_t portraits[];
} scene_t;

static scene_t *scene;
static dotr_viewer_host_t viewer;
static uint32_t observed;
static int listener=-1;

static int failed(void) { return errno ? -errno : -EIO; }
static uint32_t medium(void) { return __atomic_load_n(&observed,__ATOMIC_ACQUIRE)+1; }

static void changed(const cdrom_media_event_t *e,void *context) {
    (void)context;
    __atomic_store_n(&observed,e->current.sequence,__ATOMIC_RELEASE);
}

static bool accepts(int mode) {
    return scene && scene->ready && !scene->closing && mode==scene->mode;
}

#include "gallery_dialog.inc"

int dotr_deck_poll(void) {
    if(!scene || scene->closing) return -ENOENT;
    if(scene->fault) return scene->fault;
    if(scene->epoch!=medium()) return -ESTALE;
    if(scene->ready) return 0;
    if(!scene->windows.medium) {
        int rc=dotr_duel_window_media_begin_deck(&scene->windows,scene->epoch);
        if(rc) return rc;
    }
    int rc=dotr_duel_window_media_poll(&scene->windows,scene->epoch,NULL);
    if(!rc && scene->editor) rc=dotr_editor_board_poll(scene->editor,scene->epoch);
    if(!rc && scene->mode==15) rc=dotr_slot_poll(&scene->slot);
    if(!rc) scene->ready=true;
    return rc;
}

static int prepare_portrait(frame_t *f,unsigned index,int row) {
    if(f->loans[index] || row==-1) return 0;
    const int16_t *loaded=f->bank.media.materials->portrait_rows;
    if(row==loaded[0] || row==loaded[1]) return 0;
    if(row<0 || row>=FACE_ROWS) return -ERANGE;
    const int first=row&~1;
    portrait_t *p=NULL;
    for(int i=0;i<scene->slots;++i) {
        portrait_t *candidate=&scene->portraits[i];
        /* Replay retirement can change the free list between polls. Only
         * the surface the pending DMA actually wrote may be published. */
        if(scene->read.request) {
            if(candidate->surface.vram!=scene->read.destination) continue;
            p=candidate;
            break;
        }
        if(candidate->surface.vram && candidate->first==first) {
            p=candidate;
            break;
        }
        if(!candidate->refs) p=candidate;
    }
    if(!p) return -EBUSY;
    if(!p->surface.vram || p->first!=first) {
        if(!p->surface.vram && pvr_txr_surface_alloc(&p->surface,128,32,
                PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0) return failed();
        p->first=-1;
        dotr_model_extent_t extent={.offset=(first/2)*FACE_BYTES,
            .logical_bytes=FACE_BYTES,.stored_bytes=FACE_BYTES};
#ifdef DOTR_TEST_ASSET_HASHES
        memcpy(extent.sha256,faces[first/2],32);
#endif
        int rc=dotr_ready_texture_step(&scene->read,"/cd/UI/DECKFACE.PVR",
                sizeof(faces)/sizeof(*faces)*FACE_BYTES,&extent,&p->surface,0);
        if(rc) return rc;
        const int16_t rows[2]={first,first+1<FACE_ROWS?first+1:-1};
        dotr_duel_window_media_t *w=&scene->windows;
        rc=dotr_duel_panel_bind(&p->materials,&f->bank.media.windows,&w->digits,w->digit_bank,
                                &p->surface,rows,&w->guide,w->button_bank);
        if(rc) return rc;
        p->first=first;
    }
    ++p->refs;
    f->loans[index]=p;
    if(scene->mode==6) f->bank.leader=&p->materials;
    return 0;
}

static int prepare(int mode) {
    if(!accepts(mode)) return -EINVAL;
    int rc=dotr_deck_poll();
    if(rc) return rc;
    if(!scene->pending) {
        for(int i=0;i<BANKS;++i)
            if(!scene->frames[i].bytes) { scene->pending=&scene->frames[i]; break; }
        if(!scene->pending) return -EBUSY;
    }
    frame_t *f=scene->pending;
    if(scene->editor)
        return dotr_editor_board_prepare(scene->editor,&f->board,&f->bank,&scene->windows,scene->epoch);
    if((mode==8 || mode==9) && (rc=prepare_dialog(f))) return rc;
    if(mode==9 || mode==15) {
        if(!f->bank.owner) {
            rc=dotr_gallery_bank_capture(&f->bank,mode,&scene->windows,scene->epoch,48);
            if(rc) return rc;
        }
        if(mode==15) {
            if((rc=dotr_slot_prepare(scene->slot,&f->slot,gallery_native_crc32))) return rc;
        } else for(unsigned i=0;i<6;++i) {
            int row=f->bank.view.custom.players[i/3].portraits[i%3];
            if((rc=prepare_portrait(f,i,row))) return rc;
        }
        if(!f->packets) {
            f->capacity=mode==15 ? 64*1024 : INITIAL_BYTES;
            f->packets=aligned_alloc(32,f->capacity);
            if(!f->packets) return -ENOMEM;
        }
        return 0;
    }
    if(!f->open) {
        if(dotr_picture_open_count(&f->pictures,DOTR_PICTURE_MAX_SLOTS)<0) return failed();
        f->open=true;
    }
    if(!f->bank.owner) {
        rc=mode==8 ? dotr_gallery_bank_capture(&f->bank,8,&scene->windows,scene->epoch,48) :
                     dotr_gallery_bank_freeze_deck(&f->bank,&scene->windows,scene->epoch);
        if(rc) return rc;
    }
    if(mode==6 && dotr_deck_portrait_visible(&f->bank.view.deck) &&
       (rc=prepare_portrait(f,0,f->bank.view.deck.portrait_row))) return rc;
    if((rc=dotr_gallery_bank_prepare_art(&f->bank,gallery_native_crc32,&f->pictures))) return rc;
    pvr_render_ticket_t prior;
    if((rc=dotr_native_world_preceding_ticket(&prior))) return rc;
    if(prior.id) {
        pvr_render_stage_t stage;
        if(pvr_render_ticket_get_stage(&prior,&stage)<0) return failed();
        if(stage<PVR_RENDER_STAGE_COMPLETE) return -EAGAIN;
    }
    if(!f->packets) {
        f->capacity=INITIAL_BYTES;
        f->packets=aligned_alloc(32,f->capacity);
        if(!f->packets) return -ENOMEM;
    }
    if(mode==8) return 0;
    return dotr_gallery_bank_prepare_ghosts(&f->bank,&scene->flights,
                                           f->packets,DOTR_GALLERY_FLIGHT_ROW_BYTES);
}

static int capture(int mode,const void **out) {
    if(!accepts(mode) || !out || !scene->pending) return -EINVAL;
    if(scene->epoch!=medium()) return -ESTALE;
    frame_t *f=scene->pending;
    if(scene->editor) {
        int rc=dotr_editor_board_capture(scene->editor,&f->board,&f->bank,&f->packets,&f->bytes);
        if(rc) return rc;
        scene->pending=NULL;
        *out=f;
        return 0;
    }
    /* Grow only for the actual layer count. No game or media tick on retry. */
    for(;;) {
        dotr_field_packet_buffer_t ui={f->packets,f->capacity,0};
        int rc;
        if(mode==9) {
            const dotr_duel_panel_materials_t *bindings[6]={0};
            for(unsigned i=0;i<6;++i)
                if(f->loans[i]) bindings[i]=&f->loans[i]->materials;
            rc=dotr_custom_append(f->bank.media.materials,&f->bank.text,&f->bank.view.custom,
                                  bindings,f->packets,f->capacity,&ui.bytes);
        } else if(mode==15) {
            rc=dotr_slot_append(&f->bank,dotr_slot_materials(scene->slot),&f->slot,&ui);
        } else rc=dotr_gallery_bank_compose(&f->bank,&ui);
        if(!rc && f->message.count) rc=append_dialog(f,&ui);
        if(rc==-ENOSPC && f->capacity<PACKET_LIMIT) {
            free(f->packets);
            f->capacity=f->capacity>PACKET_LIMIT/2 ? PACKET_LIMIT : f->capacity*2;
            f->packets=aligned_alloc(32,f->capacity);
            if(!f->packets) return -ENOMEM;
            continue;
        }
        if(rc || !ui.bytes) return rc ? rc : -ENODATA;
        f->bytes=ui.bytes;
        scene->pending=NULL;
        *out=f;
        return 0;
    }
}

static frame_t *lookup(const void *frame) {
    if(scene) for(int i=0;i<BANKS;++i)
        if(frame==&scene->frames[i] && scene->frames[i].bytes) return &scene->frames[i];
    return NULL;
}

static int submit(const void *frame,const dotr_fade_color_t *fades,size_t n,
                  pvr_render_ticket_t *ticket) {
    frame_t *f=lookup(frame);
    if(!f || scene->epoch!=medium()) return -ESTALE;
    int rc=dotr_gallery_bank_activate(&f->bank);
    if(rc) return rc;
    if(f->message.count && pvr_set_pal_entries(DIALOG_INK*16,dotr_card_palette(),16)<0)
        return failed();
    if(scene->editor) return dotr_editor_board_submit(&f->board,fades,n,ticket);
    dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT]={
        [DOTR_WORLD_ORDERED_UI]={f->packets,f->bytes}
    };
    return dotr_native_world_submit_letterboxed(spans,fades,n,ticket);
}

static int retire(frame_t *f) {
    if(scene->editor) {
        int rc=dotr_editor_bank_retire(scene->editor,&f->board,false);
        if(rc) return rc;
        free(f->packets);
        f->packets=NULL;
    }
    if(f->bank.owner) {
        int rc=dotr_gallery_bank_retire(&f->bank);
        if(rc) return rc;
    }
    if(scene->slot) dotr_slot_release(&f->slot);
    for(unsigned i=0;i<6;++i) {
        if(f->loans[i]) --f->loans[i]->refs;
        f->loans[i]=NULL;
    }
    /* Reuse the common size. Drop an exceptional high-water allocation
     * after a small frame or at shutdown, never on a replayable bank. */
    if(f->capacity>INITIAL_BYTES && f->bytes<=INITIAL_BYTES) {
        free(f->packets);
        f->packets=NULL;
        f->capacity=0;
    }
    f->frozen=false;
    f->dialog_ready=false;
    f->message.count=0;
    f->bytes=0;
    return 0;
}

static void release(const void *frame) {
    frame_t *f=lookup(frame);
    int rc=f ? retire(f) : -ESTALE;
    if(rc && scene) scene->fault=rc;
}

static int close_scene(void) {
    if(!scene) return 0;
    scene->closing=true;
    int rc=dotr_ready_texture_drain(&scene->read);
    if(rc) return rc;
    if((rc=drain_dialog())) return rc;
    if((rc=dotr_slot_drain(scene->slot))) return rc;
    if(scene->pending) {
        if(scene->pending->open && (rc=dotr_picture_cancel(&scene->pending->pictures))) return rc;
        if((rc=retire(scene->pending))) return rc;
        scene->pending=NULL;
    }
    for(int i=0;i<BANKS;++i) {
        frame_t *f=&scene->frames[i];
        if(f->bytes) return scene->fault ? scene->fault : -EBUSY;
        if(scene->editor && (rc=dotr_editor_bank_retire(scene->editor,&f->board,true))) return rc;
        if(f->open) {
            if(dotr_picture_close(&f->pictures)<0) return failed();
            f->open=false;
        }
        free(f->packets);
        f->packets=NULL;
    }
    for(int i=0;i<scene->slots;++i)
        if(scene->portraits[i].refs) return -EBUSY;
    if((rc=dotr_editor_board_close(&scene->editor))) return rc;
    if((rc=dotr_slot_close(&scene->slot))) return rc;
    if(scene->dialog) {
        if((rc=dotr_card_text_close(&scene->dialog->text))) return rc;
        free(scene->dialog);
        scene->dialog=NULL;
    }
#ifdef DOTR_SCENE_BANKS
    dotr_menu_windows_offer(&scene->windows,medium());
#endif
    if(scene->windows.medium && (rc=dotr_duel_window_media_close(&scene->windows))) return rc;
    if(listener>=0 && cdrom_media_event_handler_remove(listener)<0) return failed();
    listener=-1;
    for(int i=0;i<scene->slots;++i)
        if(scene->portraits[i].surface.vram) pvr_txr_surface_release(&scene->portraits[i].surface);
    free(scene);
    scene=NULL;
    return 0;
}

static int enter(int mode) {
    static const dotr_native_world_renderer_t renderer={
        .accepts=accepts,.prepare=prepare,.capture=capture,.submit=submit,.release=release,
        .close=close_scene,.tile_major=true,.vertex_buffer_bytes=DOTR_VIEWER_TA_BYTES,
        .viewer=&viewer,
    };
    if(scene) return -EBUSY;
    int rc=dotr_native_world_switch(&renderer);
    if(rc) return rc;
    const int slots=mode==9 ? 6*BANKS : mode==6 ? BANKS : 0;
    const size_t bytes=sizeof(scene_t)+slots*sizeof(portrait_t);
    scene_t *next=aligned_alloc(32,(bytes+31u)&~(size_t)31);
    if(!next) return -ENOMEM;
    memset(next,0,bytes);
    next->mode=mode;
    next->slots=slots;
    listener=cdrom_media_event_handler_add(changed,NULL);
    if(listener<0) {
        rc=failed();
        free(next);
        return rc;
    }
    next->epoch=medium();
#ifdef DOTR_SCENE_BANKS
    dotr_menu_windows_take(&next->windows,next->epoch);
#endif
    scene=next;
    return mode==13 ? dotr_editor_board_open(&next->editor,next->epoch,NULL) : 0;
}

int dotr_deck_enter(void) { return enter(6); }
int dotr_custom_enter(void) { return enter(9); }
int dotr_trade_enter(void) { return enter(8); }
int dotr_editor_enter(void) { return enter(13); }
int dotr_slot_enter(void) { return enter(15); }

int dotr_deck_leave(void) {
    return scene ? dotr_native_world_switch(NULL) : 0;
}

/* Borrow projection storage only during mode 7. The viewer closes its own
 * slot, room and packets before returning this block, even on an early exit. */
typedef struct {
    dotr_viewer_mode_t mode;
    dotr_viewer_slot_t slot;
    dotr_viewer_room_t room;
    dotr_practice_model_work_t work;
    _Alignas(32) retained_sample_t samples[7040];
    _Alignas(32) dotr_model_material_t materials[256];
    _Alignas(32) dotr_model_motion_tracks_t tracks[264];
    _Alignas(32) dotr_model_pose_t pose[132];
    _Alignas(32) dotr_model_point_joint_t joints[132];
    _Alignas(32) dotr_model_vertex_t vertices[7040];
    _Alignas(32) bool accepted[7040];
    _Alignas(32) uint8_t packets[DOTR_VIEWER_PACKET_LIMIT];
} projection_t;

static projection_t *projection;
static int viewer_listener=-1;

static int return_work(void) {
    if(viewer_listener>=0 && cdrom_media_event_handler_remove(viewer_listener)<0) return failed();
    viewer_listener=-1;
    free(projection);
    projection=NULL;
    viewer=(dotr_viewer_host_t){.resume=dotr_deck_enter};
    return 0;
}

int dotr_deck_open_viewer(dotr_viewer_host_t *parent,unsigned xax) {
    if(parent!=&viewer || !scene || scene->epoch!=medium()) return -ESTALE;
    if(!projection) {
        projection_t *p=aligned_alloc(32,sizeof(*p));
        if(!p) return -ENOMEM;
        memset(p,0,offsetof(projection_t,samples));
        viewer_listener=cdrom_media_event_handler_add(changed,NULL);
        if(viewer_listener<0) { int rc=failed(); free(p); return rc; }
        p->work=(dotr_practice_model_work_t){
            .samples=p->samples,.sample_capacity=7040,.materials=p->materials,.material_capacity=256,
            .tracks=p->tracks,.track_capacity=264,
            .project={.pose=p->pose,.pose_capacity=132,.joint_storage=p->joints,
                      .joint_bytes=sizeof(p->joints),.vertices=p->vertices,
                      .accepted=p->accepted,.vertex_capacity=7040},
        };
        projection=p;
        viewer=(dotr_viewer_host_t){
            .resume=dotr_deck_enter,.medium=medium,.verify=NULL,.retired=return_work,
            .mode=&p->mode,.slot=&p->slot,.room=&p->room,.work=&p->work,
            .lists={{p->packets,768*1024,0},{p->packets+768*1024,128*1024,0},
                    {p->packets+896*1024,128*1024,0}},
        };
    }
    int rc=dotr_viewer_enter(parent,xax);
    if(rc && rc!=-EAGAIN) {
        int cleanup=return_work();
        if(cleanup) return cleanup;
    }
    return rc;
}
