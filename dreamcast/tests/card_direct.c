/* Real popup slots, PAL4 layouts and SHA, with controlled file and PVR edges. */
#include "card_assets.generated.h"
#include "card_text_io.h"
#include <errno.h>
#include <string.h>

extern const uint8_t package[];
static dotr_card_text_scene_t scene;
static const dotr_card_text_source_t source = {
    card_text_package_bytes, card_text_assets,
    sizeof(card_text_assets) / sizeof(*card_text_assets)
};
static _Alignas(32) uint8_t memory[4][131072];
static unsigned reads, allocated, released;
static int busy, delayed, corrupt, failed;
static pvr_render_stage_t stage;
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first=__LINE__; } while(0)

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,
        pvr_txr_surface_format_t fmt,pvr_txr_surface_layout_t layout,bool mip) {
    CHECK(!s->vram && !mip && fmt==PVR_TXR_SURFACE_PAL4BPP && layout==PVR_TXR_SURFACE_TWIDDLED);
    if(pvr_txr_surface_init(s,w,h,fmt,layout,mip)<0) return -1;
    unsigned i=0;
    while(i<4 && s!=&scene.slots[i].surface) ++i;
    CHECK(i<4 && s->byte_size<=sizeof(memory[0]));
    if(i>=4) return -1;
    s->vram=memory[i];
    s->capacity=s->byte_size;
    ++allocated;
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    if(s->vram) {
        CHECK(!scene.read.request);
        ++released;
    }
    memset(s,0,sizeof(*s));
}

int dotr_vram_read_range_begin(dotr_vram_read_t *r,const char *path,size_t size,
        size_t off,void *dest,size_t n,size_t capacity) {
    CHECK(!strcmp(path,"/cd/UI/CARDTEXT.PVR") && size==card_text_package_bytes);
    CHECK(!r->request && n==capacity && off+n<=size && !((off|n)&2047));
    CHECK(dest==memory[scene.pending_slot] && !scene.slots[scene.pending_slot].asset);
    if(busy) return -EBUSY;
    *r=(dotr_vram_read_t){.request=(void *)(package+off),.destination=dest,.bytes=n};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); r->cancelled=1; }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t verify) {
    CHECK(r->request && !verify);
    if(delayed) return -EAGAIN;
    memcpy(r->destination,r->request,r->bytes);
    if(corrupt) ((uint8_t *)r->destination)[r->bytes-1]^=1;
    int rc=r->cancelled ? -ECANCELED : failed;
    *r=(dotr_vram_read_t){0};
    return rc;
}
int pvr_set_pal_entries(uint32_t bank,const uint32_t *data,size_t count) {
    CHECK(!bank && count==16 && data==card_text_palette);
    return 0;
}
void pvr_set_pal_format(pvr_palfmt_t fmt) { CHECK(fmt==PVR_PAL_ARGB8888); }
void pvr_scene_begin(void) { CHECK(!scene.pending); }
int pvr_prim(const void *ptr,size_t n) { (void)ptr; (void)n; CHECK(0); return -1; }
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t l,int fmt,int w,int h,
                      pvr_ptr_t addr,pvr_filter_mode_t m) {
    CHECK(l==PVR_LIST_TR_POLY && w && h && addr && m==PVR_FILTER_NONE);
    CHECK(fmt==(PVR_TXRFMT_PAL4BPP|PVR_TXRFMT_4BPP_PAL(34)));
    memset(c,0,sizeof(*c));
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(h,0x11,sizeof(*h));
}
int dotr_pvr_enter_ordered_pass(void) { return 0; }
int pvr_scene_finish_tracked(pvr_render_ticket_t *ticket) { ticket->id=17; return 0; }
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *ticket,pvr_render_stage_t *out) {
    CHECK(ticket->id==17);
    *out=stage;
    return 0;
}
__attribute__((noinline)) void card_result(void) { for(;;) {} }

int main(void) {
    dotr_card_popups_t ui={.count=1};
    CHECK(!dotr_card_text_open(&scene,0,card_text_palette));
    for(unsigned i=0;i<source.asset_count;++i) {
        unsigned slot=i%4;
        const dotr_card_text_asset_t *asset=&card_text_assets[i];
        ui.dialogs[0]=(dotr_card_popup_t){.slot=slot,.message=asset->message};
        CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN);
        CHECK(dotr_card_text_begin(&scene)==-EBUSY && dotr_card_text_close(&scene)==-EBUSY);
        CHECK(!dotr_card_text_prepare(&scene,&source,&ui));
        CHECK(scene.slots[slot].asset==asset && !scene.pending);
        CHECK(!memcmp(memory[slot],package+asset->extent.offset,asset->extent.logical_bytes));
        CHECK(!dotr_card_text_prepare(&scene,&source,&ui) && reads==i+1);
    }
    CHECK(!dotr_card_text_begin(&scene));
    pvr_render_ticket_t ticket;
    CHECK(!dotr_card_text_finish(&scene,&ticket));
    stage=PVR_RENDER_STAGE_QUEUED;
    CHECK(dotr_card_text_retire(&scene)==-EAGAIN);
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EBUSY);
    CHECK(dotr_card_text_close(&scene)==-EBUSY);
    stage=PVR_RENDER_STAGE_COMPLETE;
    CHECK(!dotr_card_text_retire(&scene));

    ui.count=4;
    for(unsigned i=0;i<4;++i)
        ui.dialogs[i]=(dotr_card_popup_t){.slot=i,.message=card_text_assets[i].message};
    busy=1;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN && !scene.read.request);
    unsigned reserved=allocated;
    busy=0;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN && allocated==reserved);
    dotr_card_popup_t swap=ui.dialogs[0];
    ui.dialogs[0]=ui.dialogs[3];
    ui.dialogs[3]=swap;
    for(unsigned i=0;i<3;++i)
        CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN);
    CHECK(!dotr_card_text_prepare(&scene,&source,&ui) && reads==source.asset_count+4);
    for(unsigned i=0;i<4;++i) CHECK(scene.slots[i].asset==&card_text_assets[i]);

    ui.count=1;
    ui.dialogs[0].message=card_text_assets[4].message;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN);
    delayed=1;
    ui.dialogs[0].message=card_text_assets[5].message;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN && scene.read.cancelled);
    CHECK(dotr_card_text_close(&scene)==-EBUSY && allocated==released+4);
    delayed=0;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN && !scene.slots[3].asset);
    corrupt=1;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EBADMSG && !scene.slots[3].asset);
    corrupt=0;
    failed=-ESTALE;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN);
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-ESTALE && !scene.slots[3].asset);
    failed=0;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN);
    ui.dialogs[0].message=UINT16_MAX;
    CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-ENOENT && !scene.pending);
    CHECK(!dotr_card_text_close(&scene) && allocated==released);
    CHECK(!dotr_card_text_attach(&scene,34));
    scene.frame.atlas.vram=memory[3];
    scene.frame.vmu.vram=memory[2];
    static dotr_card_commands_t commands;
    for(unsigned i=0;i<source.asset_count;++i) {
        ui.dialogs[0]=(dotr_card_popup_t){.slot=0,.message=card_text_assets[i].message};
        CHECK(dotr_card_text_prepare(&scene,&source,&ui)==-EAGAIN);
        CHECK(dotr_card_popup_pack(&scene,&ui.dialogs[0],0,0,&commands)==-EBUSY);
        CHECK(!dotr_card_text_prepare(&scene,&source,&ui));
        for(unsigned kind=20;kind<=22;++kind) {
            ui.dialogs[0].kind=kind;
            CHECK(!dotr_card_popup_pack(&scene,&ui.dialogs[0],0,i&1,&commands));
            CHECK(commands.bytes && commands.bytes<=sizeof(commands.data) && !(commands.bytes&31));
        }
    }
    ui.dialogs[0].message=UINT16_MAX;
    CHECK(dotr_card_popup_pack(&scene,&ui.dialogs[0],0,0,&commands)==-ESTALE && !commands.bytes);
    scene.frame.atlas.vram=scene.frame.vmu.vram=NULL;
    CHECK(!dotr_card_text_close(&scene) && allocated==released);
    card_result();
}
