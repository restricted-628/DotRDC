/* Run the real deck owner against controlled display, file and game edges.
 * Texture verification uses the actual SHA routine and two cooked pairs. */
#include <arch/timer.h>
#define timer_ms_gettime64() 500u
#include "../graphics/deck_world.c"
#undef timer_ms_gettime64
#include "../graphics/practice_field_preview.c"

extern const unsigned char pairs[];
static unsigned checks,errors,line,used,allocated,released,reads,polls,ticks,attempts,submits;
static unsigned art_delay,cancelled,desired,damage;
static const dotr_native_world_renderer_t *driver;
static _Alignas(32) unsigned char arena[4*1024*1024],textures[3][8192];
#define CHECK(e) do { ++checks; if(!(e)) {++errors; if(!line) line=__LINE__;} } while(0)
__attribute__((noinline)) int deck_result(void) { return errors!=0; }

void *__wrap_aligned_alloc(size_t alignment,size_t bytes) {
    CHECK(alignment==32 && !(bytes%32));
    if(bytes>sizeof(arena)-used) return NULL;
    used+=bytes;
    return arena+used-bytes;
}
void __wrap_free(void *p) { (void)p; }
int cdrom_media_event_handler_add(cdrom_media_event_callback_t cb,void *arg) {
    CHECK(cb && !arg);
    return 42;
}
int cdrom_media_event_handler_remove(int id) { CHECK(id==42); return 0; }
int dotr_native_world_switch(const dotr_native_world_renderer_t *r) {
    int rc=driver ? driver->close() : 0;
    if(!rc) driver=r;
    return rc;
}
int dotr_native_world_preceding_ticket(pvr_render_ticket_t *t) { t->id=0; return 0; }
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t,pvr_render_stage_t *s) {
    (void)t; (void)s; CHECK(0); return -1;
}
int dotr_native_world_submit_letterboxed(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
        const dotr_fade_color_t *f,size_t n,pvr_render_ticket_t *t) {
    size_t size=spans[DOTR_WORLD_ORDERED_UI].bytes;
    CHECK(!n && !f && !t && (size==262144 || size==262176 || (scene->mode==15 && size==32)));
    ++submits;
    return 0;
}
int dotr_duel_window_media_begin_deck(dotr_duel_window_media_t *w,uint32_t m) {
    w->medium=m;
    w->panel_materials.portrait_rows[0]=60;
    return 0;
}
int dotr_duel_window_media_poll(dotr_duel_window_media_t *w,uint32_t m,dotr_model_verify_t v) {
    CHECK(w->medium==m && v);
    return ++polls==1 ? -EAGAIN : 0;
}
int dotr_duel_window_media_close(dotr_duel_window_media_t *w) { w->medium=0; return 0; }
static unsigned draining;
int dotr_picture_cancel(dotr_picture_frame_t *p) {
    CHECK(p==&scene->pending->pictures);
    if(draining) { --draining; return -EAGAIN; }
    return 0;
}
int dotr_picture_open_count(dotr_picture_frame_t *p,unsigned n) {
    CHECK(n==4 && !p->state); p->state=1; return 0;
}
int dotr_picture_close(dotr_picture_frame_t *p) { CHECK(p->state==1); p->state=0; return 0; }
int dotr_gallery_bank_freeze_deck(dotr_gallery_bank_t *b,dotr_duel_window_media_t *w,uint32_t m) {
    CHECK(!b->owner && m==w->medium);
    b->owner=w;
    b->media.materials=&w->panel_materials;
    b->view.deck.columns[1].visible=true;
    b->view.deck.columns[1].x=328;
    b->view.deck.portrait_row=desired;
    ++ticks;
    return 0;
}
int dotr_gallery_bank_prepare_art(dotr_gallery_bank_t *b,const uint32_t *crc,dotr_picture_frame_t *p) {
    CHECK(b->owner && crc==gallery_native_crc32 && p->state);
    if(art_delay) { --art_delay; return -EAGAIN; }
    return 0;
}
int dotr_gallery_bank_prepare_ghosts(dotr_gallery_bank_t *b,dotr_gallery_flight_cache_t *c,
                                     void *scratch,size_t n) {
    CHECK(b->owner && c && scratch && n==32768); return 0;
}
int dotr_gallery_bank_compose(const dotr_gallery_bank_t *b,dotr_field_packet_buffer_t *ui) {
    if(b->mode==8) CHECK(!b->leader);
    else CHECK(b->leader && b->leader->portrait_rows[desired%2]==(int)desired);
    ++attempts;
    if(ui->capacity<262144) return -ENOSPC;
    ui->bytes=262144;
    return 0;
}
int dotr_gallery_bank_retire(dotr_gallery_bank_t *b) { memset(b,0,sizeof(*b)); return 0; }
int dotr_gallery_bank_activate(const dotr_gallery_bank_t *b) { CHECK(b->owner); return 0; }
int dotr_duel_panel_bind(dotr_duel_panel_materials_t *out,const dotr_duel_window_view_t *w,
        const pvr_txr_surface_t *d,unsigned bank,const pvr_txr_surface_t *p,const int16_t rows[2],
        const pvr_txr_surface_t *g,unsigned gb) {
    (void)w; (void)d; (void)bank; (void)g; (void)gb;
    CHECK(p->vram && (scene->mode==9 ? rows[0]==2 || rows[0]==698 :
                      rows[0]==(int)(desired&~1u)));
    CHECK(!memcmp(p->vram,pairs+(rows[0]==698 ? 8192 : 0),8192));
    memcpy(out->portrait_rows,rows,sizeof(out->portrait_rows));
    return 0;
}
int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    if(layout==PVR_TXR_SURFACE_VQ) {
        CHECK(w==h && (w==128 || w==256 || w==512) && fmt==PVR_TXR_SURFACE_ARGB1555 && !mip);
        size_t n=2048+w*h/4;
        *s=(pvr_txr_surface_t){.width=w,.height=h,.layout=layout,.format=fmt,
            .capacity=n,.byte_size=n,.vram=__wrap_aligned_alloc(32,n)};
        ++allocated;
        return s->vram ? 0 : -1;
    }
    CHECK(w==128 && h==32 && fmt==PVR_TXR_SURFACE_ARGB1555 &&
          layout==PVR_TXR_SURFACE_TWIDDLED && !mip && allocated-released<3);
    s->vram=textures[allocated++%3];
    s->capacity=s->byte_size=8192;
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) { CHECK(s->vram); ++released; s->vram=NULL; }
int dotr_vram_read_range_begin(dotr_vram_read_t *r,const char *path,size_t length,size_t offset,
                              void *dest,size_t bytes,size_t capacity) {
#ifdef SLOT_DATA
    if(scene->mode==15) {
        extern const unsigned char slot_data[];
        int sheet=!strcmp(path,"/cd/UI/SLOT.PVR");
        CHECK(sheet || !strcmp(path,"/cd/DATA/PICTURE.VQ"));
        CHECK(length==(sheet ? 153600 : DOTR_PICTURE_COUNT*DOTR_PICTURE_BYTES));
        CHECK(offset+bytes<=(sheet ? 153600 : 55296) && capacity==bytes && !r->request);
        r->destination=dest; r->bytes=bytes; r->request=r;
        memcpy(dest,slot_data+(sheet ? 0 : 153600)+offset,bytes);
        if(damage) ((unsigned char *)dest)[5]^=1;
        ++reads;
        return 0;
    }
#endif
    CHECK(!strcmp(path,"/cd/UI/DECKFACE.PVR") && length==2867200 && offset==desired/2*8192);
    CHECK(bytes==8192 && capacity==8192 && !r->request);
    r->destination=dest; r->bytes=bytes; r->request=r;
    memcpy(dest,pairs+(desired==698 ? 8192 : 0),8192);
    if(damage) ((unsigned char *)dest)[5]^=1;
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); ++cancelled; }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t verifier) {
    CHECK(r->request && !verifier);
    if(cancelled==1) return -EAGAIN;
    r->request=NULL;
    return cancelled ? -ECANCELED : 0;
}

#include "editor_board.inc"
#include "gallery_dialog.inc"
#include "slot_owner.inc"
int dotr_custom_append(const dotr_duel_panel_materials_t *m,const dotr_deck_text_t *t,
                       const dotr_custom_frame_t *f,const dotr_duel_panel_materials_t *const faces[6],
                       void *dst,size_t cap,size_t *used_bytes) {
    CHECK(m && t && dst && cap>=32);
    for(int i=0;i<6;++i) {
        int row=f->players[i/3].portraits[i%3];
        CHECK(faces[i] && faces[i]->portrait_rows[row&1]==row);
    }
    *used_bytes=32;
    return 0;
}

int main(void) {
    const void *a=NULL,*b=NULL,*c=NULL;
    CHECK(!dotr_deck_enter() && driver && !driver->accepts(6));
    CHECK(used==((sizeof(scene_t)+BANKS*sizeof(portrait_t)+31u)&~31u));
    CHECK(dotr_deck_poll()==-EAGAIN && !driver->accepts(6));
    CHECK(!dotr_deck_poll() && driver->accepts(6) && !driver->accepts(8));
    desired=2;
    art_delay=1;
    CHECK(driver->prepare(6)==-EAGAIN && ticks==1 && reads==1);
    CHECK(driver->prepare(6)==-EAGAIN && ticks==1 && reads==1);
    CHECK(!driver->prepare(6) && !driver->capture(6,&a) && ticks==1 && attempts==2);
    desired=3;
    CHECK(!driver->prepare(6) && !driver->capture(6,&b) && reads==1 && ticks==2);
    CHECK(lookup(b)->loans[0]==lookup(a)->loans[0] && lookup(a)->loans[0]->refs==2);
    desired=698;
    CHECK(driver->prepare(6)==-EAGAIN && reads==2);
    CHECK(!driver->prepare(6) && !driver->capture(6,&c) && ticks==3 && attempts==6);
    CHECK(lookup(c)->loans[0]!=lookup(a)->loans[0] && lookup(c)->bank.leader->portrait_rows[1]==-1);
    CHECK(!driver->submit(a,NULL,0,NULL) && !driver->submit(a,NULL,0,NULL) && submits==2);
    driver->release(a);
    CHECK(driver->submit(a,NULL,0,NULL)==-ESTALE && lookup(b)->loans[0]->refs==1);
    unsigned before=used;
    CHECK(!driver->prepare(6) && !driver->capture(6,&a) && ticks==4 && attempts==7);
    CHECK(used==before && reads==2);
    driver->release(a);
    ++observed;
    CHECK(driver->submit(c,NULL,0,NULL)==-ESTALE && ticks==4);
    driver->release(b);
    driver->release(c);
    CHECK(!dotr_deck_leave() && !driver && released==2);
    CHECK(!dotr_deck_enter() && !dotr_deck_poll());
    art_delay=draining=1;
    CHECK(driver->prepare(6)==-EAGAIN && driver->prepare(6)==-EAGAIN);
    CHECK(dotr_deck_leave()==-EAGAIN && scene->pending->bank.owner && allocated==released+1);
    CHECK(!dotr_deck_leave() && !driver && allocated==released);
    CHECK(!dotr_deck_enter() && !dotr_deck_poll());
    damage=1;
    CHECK(driver->prepare(6)==-EAGAIN && driver->prepare(6)==-EBADMSG && ticks==6);
    CHECK(!dotr_deck_leave() && allocated==released);
    /* A replay can retire while the next pair is still being read. The
     * newly free slot must not steal the in-flight portrait's completion. */
    used=damage=0;
    CHECK(!dotr_deck_enter() && !dotr_deck_poll());
    desired=2;
    CHECK(driver->prepare(6)==-EAGAIN);
    CHECK(!driver->prepare(6) && !driver->capture(6,&a));
    desired=698;
    CHECK(driver->prepare(6)==-EAGAIN && scene->read.request);
    void *target=scene->read.destination;
    CHECK(target!=lookup(a)->loans[0]->surface.vram);
    driver->release(a);
    CHECK(!driver->prepare(6) && !driver->capture(6,&b));
    CHECK(lookup(b)->loans[0]->surface.vram==target);
    driver->release(b);
    CHECK(!dotr_deck_leave() && allocated==released);
    CHECK(!dotr_deck_enter() && !dotr_deck_poll());
    CHECK(driver->prepare(6)==-EAGAIN);
    CHECK(dotr_deck_leave()==-EAGAIN && cancelled==1 && allocated==released+1);
    CHECK(!dotr_deck_leave() && allocated==released && !driver);
    used=cancelled=0;
    unsigned was=ticks, io=reads;
    CHECK(!dotr_custom_enter() && !dotr_deck_poll());
    CHECK(driver->accepts(9) && !driver->accepts(6) && !driver->accepts(13));
    desired=2;
    CHECK(driver->prepare(9)==-EAGAIN);
    desired=698;
    CHECK(driver->prepare(9)==-EAGAIN);
    CHECK(!driver->prepare(9) && !driver->capture(9,&a));
    CHECK(ticks==was+1 && reads==io+2 && lookup(a)->loans[0]->refs==4);
    CHECK(!driver->prepare(9) && !driver->capture(9,&b) && reads==io+2);
    driver->release(a);
    CHECK(lookup(b)->loans[2]->refs==2);
    driver->release(b);
    CHECK(!dotr_deck_leave() && allocated==released);
    used=0;
    was=ticks; io=reads;
    CHECK(!dotr_trade_enter() && !dotr_deck_poll());
    CHECK(driver->accepts(8) && !driver->accepts(9));
    art_delay=1;
    CHECK(driver->prepare(8)==-EAGAIN);
    CHECK(!driver->prepare(8) && !driver->capture(8,&a) && ticks==was+1 && reads==io);
    CHECK(!driver->submit(a,NULL,0,NULL) && !driver->submit(a,NULL,0,NULL));
    driver->release(a);
    CHECK(!dotr_deck_leave() && allocated==released);
    dialog_checks();
    slot_checks();
    editor_checks();
    return deck_result();
}
