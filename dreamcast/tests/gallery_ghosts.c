/* SH-4 game capture, KOS headers and packet builders. The device endpoints
 * below model one outstanding RTT, not a live screen or a pixel oracle. */
#include "gallery_bank.h"
#include "gallery_window.h"
#include "native_pvr.h"
#include <errno.h>
#include <string.h>

extern int start_gallery_flights(void);
extern unsigned flight_time(void);
static dotr_gallery_flight_cache_t cache;
static dotr_gallery_bank_t a,b,c;
static _Alignas(32) uint8_t scratch[DOTR_GALLERY_FLIGHT_ROW_BYTES], out[1056], saved[1056];
static unsigned starts, frees, busy, bad, calls, reject, rows, high, malformed;
static pvr_render_ticket_t pending;
static pvr_render_stage_t stage;

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t f,
                          pvr_txr_surface_layout_t l,bool mip) {
    if(w!=320 || h<64 || h>512 || f!=PVR_TXR_SURFACE_RGB565 ||
       l!=PVR_TXR_SURFACE_STRIDE || mip) ++bad;
    *s=(pvr_txr_surface_t){.vram=(pvr_ptr_t)(0xa4200000+starts*0x80000),.width=w,.height=h};
    high=h;
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    if(!s->vram || (pending.target==s->vram && stage<PVR_RENDER_STAGE_COMPLETE)) ++bad;
    s->vram=NULL;
    ++frees;
}
int pvr_check_ready(void) { return busy ? -1 : 0; }
int pvr_wait_ready(void) { if(busy) ++bad; return 0; }
static unsigned binds;
void pvr_txr_set_stride(size_t pitch) {
    if(pitch!=320 || stage<PVR_RENDER_STAGE_COMPLETE) ++bad;
    ++binds;
}
void dotr_pvr_prepare_ordered(void) {}
int pvr_scene_begin_rtt(pvr_ptr_t v,uint32_t w,uint32_t h,uint32_t stride) {
    if(w!=304 || h>high || h%54 || stride!=320) ++bad;
    ++starts;
    pending=(pvr_render_ticket_t){.target=v,.width=w,.height=h,.stride=stride,.id=starts,.to_texture=1};
    stage=PVR_RENDER_STAGE_RENDERING;
    rows=0;
    return 0;
}
int dotr_pvr_enter_ordered_pass(void) { return 0; }
int pvr_scene_set_background_plane(const pvr_background_plane_t *bg) {
    if(!bg || bg->vertices[2].y!=2*pending.height) ++bad;
    return 0;
}
int pvr_list_begin(pvr_list_t list) { if(list!=PVR_LIST_TR_POLY) ++bad; return 0; }
int pvr_list_finish(void) { return 0; }
int pvr_prim(const void *data,size_t bytes) {
    ++calls;
    if(reject) { errno=EIO; return -1; }
    const pvr_vertex_t *v=data;
    if(data!=scratch || bytes>sizeof(scratch) || bytes<1280 || bytes%32 ||
       v[1].x!=0 || v[1].y!=54*rows || v[6].x!=304 || v[6].y!=54*(rows+1)) ++bad;
    for(size_t i=1;i<bytes/32;++i)
        if((v[i].flags==PVR_CMD_VERTEX || v[i].flags==PVR_CMD_VERTEX_EOL) &&
           (v[i].x<0 || v[i].x>304 || v[i].y<54*rows || v[i].y>54*(rows+1))) ++bad;
    ++rows;
    return 0;
}
int pvr_scene_finish_tracked(pvr_render_ticket_t *t) {
    *t=pending;
    if(malformed) t->stride=64;
    return 0;
}
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t,pvr_render_stage_t *s) {
    if(t->target!=pending.target || t->id!=pending.id) ++bad;
    *s=stage;
    return 0;
}
static int prepare(dotr_gallery_bank_t *bank) {
    return dotr_gallery_bank_prepare_ghosts(bank,&cache,scratch,sizeof(scratch));
}
static int capture(dotr_gallery_bank_t *bank, dotr_duel_window_media_t *owner) {
    return dotr_gallery_bank_capture(bank,6,owner,7,48);
}

void check_gallery_ghosts(dotr_duel_window_media_t *owner,void (*check)(int)) {
    dotr_field_packet_buffer_t ui={out,sizeof(out),0};
    check(start_gallery_flights() && flight_time()==128);
    owner->panel_materials.portrait_rows[1]=-1;
    check(capture(&a,owner)==-ENOENT && !a.owner && !owner->assets.frames[0] && flight_time()==128);
    owner->panel_materials.portrait_rows[1]=853;
    check(!capture(&a,owner) && flight_time()==112 && a.view.deck.ghost_count==8);
    check(dotr_gallery_bank_ghosts(&a,&ui)==-EAGAIN && !ui.bytes);
    check(dotr_gallery_bank_prepare_ghosts(&a,&cache,scratch,sizeof(scratch)-1)==-ENOSPC);
    busy=1;
    check(prepare(&a)==-EAGAIN && !starts);
    busy=0;
    check(prepare(&a)==-EAGAIN && starts==1 && rows==8 && calls==8 && high==512);
    check(prepare(&a)==-EAGAIN && dotr_gallery_bank_retire(&a)==-EAGAIN && !frees);
    check(dotr_gallery_bank_ghosts(&a,&ui)==-EAGAIN && !ui.bytes && flight_time()==112 &&
          dotr_gallery_bank_activate(&a)==-ESTALE && !binds);
    stage=PVR_RENDER_STAGE_COMPLETE;
    check(!prepare(&a) && !bad && !binds && !dotr_gallery_bank_activate(&a) && binds==1);
    ui.capacity--;
    check(dotr_gallery_bank_ghosts(&a,&ui)==-ENOSPC && !ui.bytes);
    ui.capacity++;
    check(!dotr_gallery_bank_ghosts(&a,&ui) && ui.bytes==sizeof(out));
    memcpy(saved,out,sizeof(out));
    const pvr_vertex_t *v=(const pvr_vertex_t *)(out+32);
    for(unsigned i=0;i<8;++i) {
        const pvr_vertex_t *q=v+i*4;
        check(q[0].x==(i&1 ? 8 : 328) && q[0].y==128+54*(i%5) &&
              q[0].argb==0xffffffff && q[0].v==54*i/512.0f &&
              q[3].v==54*(i+1)/512.0f && q[3].u==304/512.0f);
    }
    check(!capture(&b,owner) && flight_time()==96);
    check(!dotr_gallery_bank_prepare_ghosts(&b,&cache,NULL,0) && b.page==a.page && starts==1);
    ui.bytes=0;
    check(!dotr_gallery_bank_activate(&b) && binds==2 &&
          !dotr_gallery_bank_ghosts(&b,&ui) && v[0].x==288 && v[0].argb==0xdfffffff);
    ui.bytes=0;
    check(!dotr_gallery_bank_ghosts(&a,&ui) && !memcmp(saved,out,sizeof(out)) && flight_time()==96);
    check(!dotr_gallery_bank_retire(&a) && !frees && b.page->refs==1);

    /* A changed inventory count invalidates the baked row. Two identical
     * cards share one tile. Clip the moving quad without stretching its UV. */
    check(!capture(&c,owner));
    dotr_deck_ghost_t *g=c.view.deck.ghosts;
    g[0].card.copies[3]^=1;
    g[0].x=-12;
    g[1].card=g[0].card;
    for(unsigned i=2;i<8;++i) g[i].opacity=0;
    check(prepare(&c)==-EAGAIN && c.page!=b.page && starts==2 && rows==1 && high==64);
    stage=PVR_RENDER_STAGE_COMPLETE;
    check(!prepare(&c));
    ui.bytes=0;
    check(!dotr_gallery_bank_ghosts(&c,&ui) && ui.bytes==288 && v[0].x==0 &&
          v[0].u==12/512.0f && v[3].v==54/64.0f && v[4].v==0);
    check(!dotr_gallery_bank_retire(&b) && frees==1);
    check(!dotr_gallery_bank_retire(&c) && frees==2);

    check(!capture(&a,owner));
    reject=1;
    check(prepare(&a)==-EAGAIN && dotr_gallery_bank_retire(&a)==-EAGAIN);
    stage=PVR_RENDER_STAGE_COMPLETE;
    check(prepare(&a)==-EIO && dotr_gallery_bank_ghosts(&a,&ui)==-EIO);
    check(!dotr_gallery_bank_retire(&a) && frees==3 && !bad);
    reject=0;

    /* A bad ticket pins the isolated device fixture until shutdown. */
    static dotr_duel_window_media_t isolated;
    isolated=*owner;
    check(!capture(&a,&isolated));
    malformed=1;
    check(prepare(&a)==-EIO && dotr_gallery_bank_retire(&a)==-EIO &&
          a.owner==&isolated && frees==3 && !bad);
}
