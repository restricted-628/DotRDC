/* SH-4: actual frame cache and direct-read verification. Two private file
 * slices stand in for the GD drive. No retail bytes in this fixture. */
#include "../graphics/campaign_map_route.c"

extern const unsigned char source_tile[], source_face[];
__asm__(".section .rodata\n.balign 32\n_source_tile:\n.incbin \"MAPEVENT.PVR\",0,32768\n"
        "_source_face:\n.incbin \"MAPFACE.PVR\",0,131072\n.text");
static route_t owner;
static _Alignas(32) uint8_t atlas[131072],tile_data[32768],packet[640];
static volatile unsigned checks,failures,first;
static int reads,allocated,delay,corrupt,ticks;
#define CHECK(x) do { ++checks; if(!(x)) { if(!first) first=__LINE__; ++failures; } } while(0)

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,
        pvr_txr_surface_format_t fmt,pvr_txr_surface_layout_t layout,bool mips) {
    CHECK(w==h && (w==256 || w==128) && !mips && layout==PVR_TXR_SURFACE_TWIDDLED);
    CHECK(fmt==PVR_TXR_SURFACE_ARGB1555);
    ++allocated;
    *s=(pvr_txr_surface_t){.width=w,.height=h,.format=fmt,.layout=layout,
        .vram=w==256 ? atlas : tile_data,.byte_size=w*h*2,.capacity=w*h*2};
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(allocated && !route->read.request);
    --allocated;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) { return PVR_TXRFMT_ARGB1555; }
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t l,int fmt,int w,int h,pvr_ptr_t ptr,pvr_filter_mode_t filter) {
    CHECK(w==h && l==PVR_LIST_TR_POLY && fmt==PVR_TXRFMT_ARGB1555);
    CHECK(w==256 ? ptr==atlas && filter==PVR_FILTER_BILINEAR : ptr==tile_data && filter==PVR_FILTER_NONE);
    memset(c,0,sizeof *c);
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(c->txr.env==PVR_TXRENV_MODULATEALPHA && c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(h,54,32);
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r,const char *path,size_t size,size_t at,
                               void *p,size_t n,size_t cap) {
    int face=!strcmp(path,"/cd/UI/MAPFACE.PVR");
    CHECK(!r->request && n==32768 && cap>=n);
    CHECK(face ? size==22*131072 && at<131072 && p==atlas+at :
        !strcmp(path,"/cd/UI/MAPEVENT.PVR") && size==EVENT_BYTES && !at && p==tile_data);
    memcpy(p,(face ? source_face : source_tile)+at,n);
    if(corrupt) ((uint8_t *)p)[7]^=1;
    *r=(dotr_vram_read_t){.request=r,.destination=p,.bytes=n};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { r->cancelled=1; }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t verify_fn) {
    CHECK(r->request && !verify_fn);
    if(delay) { delay=0; return -EAGAIN; }
    r->request=NULL;
    return r->cancelled ? -ECANCELED : 0;
}
int dotr_campaign_face_capture(dotr_campaign_face_part_t *p,size_t max,size_t *n,
                               dotr_campaign_face_ready_t ready,void *ctx) {
    ++ticks;
    CHECK(max && !ready(ctx,0) && !ready(ctx,0) && ready(ctx,22)==-ERANGE);
    *n=1;
    *p=(dotr_campaign_face_part_t){.resource=0,.u1=64,.v1=64};
    return 0;
}
int dotr_campaign_map_quad_append(dotr_map_quad_writer_t *w,const dotr_campaign_ui_quad_t *q) {
    CHECK(0); return -EIO;
}
int dotr_map_rival_finish(dotr_campaign_map_frame_t *f,const pvr_render_ticket_t *p) { return 0; }
int dotr_campaign_crop_retire(dotr_campaign_map_frame_t *f) { return 0; }
int dotr_practice_actor_frame_retire(dotr_practice_actor_frame_t *f) { return 0; }

__attribute__((noinline)) void route_result(void) { __asm__ volatile("nop"); }
int main(void) {
    route=&owner;
    dotr_field_packet_buffer_t ui={packet,sizeof packet,0};
    dotr_map_layer_sink_t s={.ordered=&ui};
    dotr_campaign_ui_quad_t q={.texture=0,.depth=0xfffff8};
    for(unsigned i=0;i<4;++i) q.corners[i]=(dotr_campaign_ui_corner_t){
        .x=(i&1)?1152:512,.y=(i&2)?768:320,.u=(i&1)?10240:0,.v=(i&2)?7168:0,
        .r=128,.g=128,.b=128,.a=64};
    /* Place only the top-left tile on screen. */
    for(s.index=0;s.index<2;++s.index) {
        ui.bytes=0;
        CHECK(!picture(&s,&q) && ui.bytes==160);
        CHECK(activate(s.index)==-ESTALE);
        int rc=-EAGAIN;
        for(unsigned i=0;i<20 && rc==-EAGAIN;++i) rc=finish(&s,NULL);
        CHECK(!rc && !finish(&s,NULL) && ui.bytes==320 && !activate(s.index));
        CHECK(ticks==(int)s.index+1 && reads==5 && allocated==2);
        CHECK(packet[0]==54 && packet[160]==54);
    }
    CHECK(!retire(0) && allocated==2 && !retire(1) && allocated==0);
    ui.bytes=0;
    CHECK(!picture(&s,&q) && finish(&s,NULL)==-EAGAIN);
    delay=1;
    CHECK(retire(2)==-EAGAIN && allocated==1 && !retire(2) && !allocated);
    ui.bytes=0;
    corrupt=1;
    CHECK(!picture(&s,&q) && finish(&s,NULL)==-EAGAIN);
    CHECK(finish(&s,NULL)==-EBADMSG && !retire(2) && !allocated);
    route_result();
    return failures!=0;
}
