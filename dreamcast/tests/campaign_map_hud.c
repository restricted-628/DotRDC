/* Simulated G1 and window loans; real direct-range verification and SH-4 writer. */
#include "campaign_map_hud.h"
#include <errno.h>
#include <string.h>

extern const unsigned char source_map_font[];
__asm__(".section .rodata\n.balign 32\n_source_map_font:\n.incbin \"MAPFONT.PVR\"\n.text");
static _Alignas(32) uint8_t atlas[131072], output[8192];
static _Alignas(32) uint8_t bases[3][16384];
static unsigned base_count;
static bool reward_header;
static dotr_map_hud_t hud;
static dotr_map_hud_t *active;
static dotr_map_panel_t panel;
static int corrupt, writes, live, held, reads, delay;
static unsigned failure;
#define REQUIRE(x) do { if(!(x) && !failure) failure=__LINE__; } while(0)

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,
        pvr_txr_surface_format_t fmt,pvr_txr_surface_layout_t layout,bool mips) {
    if(fmt==PVR_TXR_SURFACE_ARGB1555) {
        REQUIRE(w==64 && h==128 && layout==PVR_TXR_SURFACE_TWIDDLED && !mips);
        if(base_count>=3) return -ENOMEM;
        *s=(pvr_txr_surface_t){.width=w,.height=h,.format=fmt,.vram=bases[base_count++]};
        return 0;
    }
    REQUIRE(!live && w==512 && h==512 && fmt==PVR_TXR_SURFACE_PAL4BPP &&
            layout==PVR_TXR_SURFACE_TWIDDLED && !mips);
    live=1;
    *s=(pvr_txr_surface_t){.width=w,.height=h,.format=fmt,.vram=atlas,
                           .byte_size=sizeof atlas,.capacity=sizeof atlas};
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    if(s->format==PVR_TXR_SURFACE_ARGB1555) {
        REQUIRE(!held && base_count);
        --base_count;
        return;
    }
    REQUIRE(live && !held && !active->read.request && s->vram==atlas);
    live=0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    REQUIRE(s->format==PVR_TXR_SURFACE_ARGB1555);
    return PVR_TXRFMT_ARGB1555;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t l,int fmt,int w,int h,pvr_ptr_t ptr,pvr_filter_mode_t filter) {
    if(w==64) {
        REQUIRE(l==PVR_LIST_TR_POLY && h==128 && filter==PVR_FILTER_BILINEAR);
        reward_header=true;
        memset(c,0,sizeof *c);
        return;
    }
    REQUIRE(l==PVR_LIST_TR_POLY && fmt && w==512 && h==512 && ptr==atlas && filter==PVR_FILTER_NONE);
    memset(c,0,sizeof *c);
}
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t l) {
    REQUIRE(l==PVR_LIST_TR_POLY);
    memset(c,0,sizeof *c);
}
void pvr_poly_compile(pvr_poly_hdr_t *hdr,const pvr_poly_cxt_t *c) {
    if(reward_header) REQUIRE(c->depth.comparison==PVR_DEPTHCMP_ALWAYS);
    reward_header=false;
    REQUIRE(c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(hdr,0,sizeof *hdr);
}
int pvr_set_pal_entries(uint32_t first,const uint32_t *v,size_t count) {
    REQUIRE(first==34*16 && v==active->font.colors[0] && count==48 && held);
    ++writes;
    return 0;
}
int dotr_duel_window_icon_bind(dotr_duel_icon_materials_t *o,const dotr_duel_window_view_t *w) {
    REQUIRE(o && held && w->generation==42);
    return 0;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r,const char *path,size_t size,size_t at,
                               void *p,size_t n,size_t cap) {
    REQUIRE(live && !strcmp(path,"/cd/UI/MAPFONT.PVR") && size==sizeof atlas &&
            (at==active->chunk*32768 || at==(active->chunk+1)*32768) &&
            !r->request && n==32768 && cap==sizeof atlas-at && p==atlas+at);
    *r=(dotr_vram_read_t){.request=r,.destination=p,.bytes=n};
    memcpy(p,source_map_font+at,n);
    if(corrupt) atlas[at+734]^=1;
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { r->cancelled=1; }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t verify) {
    REQUIRE(r->request && !verify);
    if(delay) { delay=0; return -EAGAIN; }
    r->request=NULL;
    return r->cancelled ? -ECANCELED : 0;
}
int dotr_duel_window_media_begin_deck(dotr_duel_window_media_t *h,uint32_t medium) {
    active=(dotr_map_hud_t *)h;
    h->medium=medium;
    return 0;
}
int dotr_duel_window_media_poll(dotr_duel_window_media_t *h,uint32_t m,dotr_model_verify_t v) {
    return h->medium==m && v ? 0 : -ESTALE;
}
int dotr_duel_window_media_acquire_panels(dotr_duel_window_media_t *h,uint32_t m,dotr_duel_panel_frame_t *f) {
    if(h->medium!=m) return -ESTALE;
    f->materials=&h->panel_materials;
    f->windows.generation=42;
    ++held;
    return 0;
}
int dotr_duel_window_media_activate_panels(dotr_duel_window_media_t *h,const dotr_duel_panel_frame_t *f) {
    return held && f->materials==&h->panel_materials ? 0 : -ESTALE;
}
int dotr_duel_windows_release(dotr_duel_window_assets_t *assets,uint32_t generation) {
    REQUIRE(held && assets==&active->windows.assets && generation==42);
    --held;
    return 0;
}
int dotr_duel_window_media_close(dotr_duel_window_media_t *h) {
    REQUIRE(h->medium==7);
    return held ? -EAGAIN : 0;
}
static int verify(const void *p,size_t n,const uint8_t *digest) { return p && n && digest; }

int map_hud_drained(void) { return !failure && !held && !live && !base_count; }

int map_hud_test(void) {
    REQUIRE(dotr_map_hud_poll(&hud,7,verify)==-EAGAIN);
    REQUIRE(dotr_map_hud_poll(&hud,9,verify)==-ESTALE);
    delay=1;
    REQUIRE(dotr_map_hud_close(&hud)==-EAGAIN && live);
    REQUIRE(!dotr_map_hud_close(&hud) && !live);
    corrupt=1;
    REQUIRE(dotr_map_hud_poll(&hud,7,verify)==-EAGAIN);
    REQUIRE(dotr_map_hud_poll(&hud,7,verify)==-EBADMSG);
    REQUIRE(dotr_map_hud_poll(&hud,7,verify)==-EBADMSG && !hud.ready);
    REQUIRE(!dotr_map_hud_close(&hud));
    corrupt=reads=0;
    for(int i=0; i<4; ++i) REQUIRE(dotr_map_hud_poll(&hud,7,verify)==-EAGAIN && !hud.ready);
    REQUIRE(!dotr_map_hud_poll(&hud,7,verify) && hud.ready && reads==4);
    REQUIRE(!memcmp(source_map_font,atlas,sizeof atlas));
    dotr_field_packet_buffer_t s={output,sizeof output,0};
    dotr_campaign_map_ui_t ui={0};
    REQUIRE(!dotr_map_hud_capture(&hud,7,&panel,&s,&ui));
    void *ctx=ui.quads.user;
    REQUIRE(ui.width(ctx,3049)==132 && ui.width(ctx,3073)==-ERANGE);
    extern uint16_t StringBlob[];
    uint16_t saved[12];
    memcpy(saved,StringBlob+4,sizeof saved);
    for(unsigned i=0;i<12;++i) StringBlob[i+4]=i+320;
    StringBlob[15]|=0x8000;
    REQUIRE(ui.width(ctx,3)==264);
    StringBlob[4]=0xa003;
    REQUIRE(ui.width(ctx,3)==12);
    StringBlob[4]=0xafff;
    REQUIRE(ui.width(ctx,3)==-EBADMSG);
    memcpy(StringBlob+4,saved,sizeof saved);
    REQUIRE(!ui.button(ctx,DOTR_KEY_START,16,64) && s.bytes==160);
    dotr_map_text_t msg={.kind=DOTR_MAP_MESSAGE,.scale_x=1,.scale_y=1,.value=3049,
                         .color={128,128,128,128}};
    s.capacity=352;
    REQUIRE(ui.text(ctx,&msg)==-ENOSPC && s.bytes==160);
    s.capacity=sizeof output;
    REQUIRE(!ui.text(ctx,&msg) && s.bytes==160+32+11*128);
    REQUIRE(!dotr_map_hud_activate(&panel,false) && writes==1);
    REQUIRE(!dotr_map_hud_activate(&panel,true) && writes==1);
    REQUIRE(!dotr_map_hud_activate(&panel,false) && writes==2);
    REQUIRE(dotr_map_hud_close(&hud)==-EAGAIN && live);
    REQUIRE(!dotr_map_hud_release(&panel) && !held);
    REQUIRE(!dotr_map_hud_close(&hud) && !live);
    return failure;
}
