/* Real crystal owner, controlled RTT device. Run at both target sizes. */
#include "../graphics/title_rose_layers.c"

volatile unsigned checks, errors;
#define CHECK(c) do { ++checks; if(!(c)) ++errors; } while(0)
static unsigned allocated, released, submitted, rendered, completed;
static _Alignas(32) uint16_t storage[2][SPRITE*SPRITE];
static pvr_ptr_t target;

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,
                          pvr_txr_surface_format_t f,pvr_txr_surface_layout_t l,bool mip) {
    CHECK(w==SPRITE && h==SPRITE && !mip && l==PVR_TXR_SURFACE_LINEAR);
    CHECK(f==PVR_TXR_SURFACE_ARGB1555 && allocated<2);
    s->vram=(pvr_ptr_t)storage[allocated++];
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(s->vram==(pvr_ptr_t)storage[released]);
    ++released;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t list,int fmt,int w,int h,
                      pvr_ptr_t p,pvr_filter_mode_t mode) {
    CHECK(w==SPRITE && h==SPRITE && mode==PVR_FILTER_BILINEAR);
    CHECK(p==(pvr_ptr_t)storage[allocated-1] && list==PVR_LIST_TR_POLY);
    CHECK(fmt==(PVR_TXRFMT_ARGB1555|PVR_TXRFMT_NONTWIDDLED));
    *c=(pvr_poly_cxt_t){0};
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(c->blend.src==PVR_BLEND_SRCALPHA && c->blend.dst==PVR_BLEND_INVSRCALPHA);
    *h=(pvr_poly_hdr_t){0};
}
int dotr_rose_bind(dotr_rose_batch_t *b,const pvr_txr_surface_t *t) {
    (void)b; (void)t; return 0;
}
int dotr_rose_prepare_inner(const dotr_rose_pair_t *p,unsigned side,
    const dotr_title_rose_input_t *i,const dotr_title_rose_camera_t *c,dotr_rose_batch_t *b) {
    (void)p; (void)i; (void)c;
    *b=(dotr_rose_batch_t){0};
    for(unsigned j=0;j<14;++j)
        b->vertices[j]=(pvr_vertex_t){.x=320,.y=224,.u=j,.argb=side};
    return 0;
}
int pvr_check_ready(void) { return 0; }
int pvr_txr_surface_begin_render_format(const pvr_txr_surface_t *s,uint32_t w,uint32_t h,uint8_t a) {
    target=s->vram;
    CHECK(target==(pvr_ptr_t)storage[rendered] && w==SPRITE && h==SPRITE && a==1);
    return 0;
}
int pvr_scene_set_background_plane(const pvr_background_plane_t *bg) {
    for(unsigned j=0;j<3;++j) CHECK(bg->vertices[j].color==0);
    return 0;
}
int dotr_pvr_enter_ordered_pass(void) { return 0; }
int pvr_list_begin(pvr_list_t l) { CHECK(l==PVR_LIST_TR_POLY); return 0; }
int pvr_list_finish(void) { return 0; }
int dotr_rose_submit(const dotr_rose_batch_t *b) {
    for(unsigned j=0;j<14;++j) {
        const pvr_vertex_t *v=&b->vertices[j];
        CHECK(v->x>SPRITE/2-.01f && v->x<SPRITE/2+.01f);
        CHECK(v->y>SPRITE/2-.01f && v->y<SPRITE/2+.01f);
        CHECK(v->argb==rendered && v->u==j);
    }
    return 0;
}
int pvr_scene_finish_tracked(pvr_render_ticket_t *t) {
    *t=(pvr_render_ticket_t){++rendered,target,SPRITE,SPRITE,SPRITE,1};
    return 0;
}
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t,pvr_render_stage_t *s) {
    *s=completed>=t->id ? PVR_RENDER_STAGE_COMPLETE : PVR_RENDER_STAGE_COMPLETE-1;
    return 0;
}
int pvr_prim(const void *p,size_t n) {
    pvr_vertex_t v[4];
    CHECK(n==sizeof(pvr_poly_hdr_t)+sizeof(v));
    memcpy(v,(const uint8_t *)p+sizeof(pvr_poly_hdr_t),sizeof(v));
    CHECK(v[0].x==(submitted ? 459 : 149) && v[0].y==280);
    CHECK(v[3].x-v[0].x==32 && v[3].y-v[0].y==32 && v[3].argb==0x80ffffff);
    ++submitted;
    return 0;
}
__attribute__((noinline)) void crystal_done(void) { __asm__ volatile(""); }
int main(void) {
    static dotr_rose_pair_t pair={.ready=true};
    static dotr_rose_layers_t o;
    dotr_rose_frame_t f={.visible=3};
    pvr_txr_surface_t texture={0};
    CHECK(!dotr_rose_layers_open(&o,&texture));
    CHECK(!dotr_rose_layers_prepare(&o,&pair,&f));
    for(unsigned i=0;i<2;++i) {
        CHECK(dotr_rose_layers_poll(&o)==-EAGAIN);
        CHECK(rendered==i+1);
        CHECK(dotr_rose_layers_poll(&o)==-EAGAIN);
        CHECK(dotr_rose_layers_close(&o)==-EAGAIN && !released);
        CHECK(dotr_rose_layers_pin(&o,64)==-EBUSY);
        ++completed;
    }
    CHECK(!dotr_rose_layers_poll(&o));
    CHECK(!dotr_rose_layers_pin(&o,64));
    CHECK(!dotr_rose_layers_emit(&o,2) && submitted==2);
    const pvr_render_ticket_t ticket={.id=3};
    CHECK(!dotr_rose_layers_submitted(&o,&ticket));
    CHECK(dotr_rose_layers_retire(&o)==-EAGAIN);
    CHECK(dotr_rose_layers_close(&o)==-EAGAIN && !released);
    ++completed;
    CHECK(!dotr_rose_layers_retire(&o));
    CHECK(!dotr_rose_layers_prepare(&o,&pair,&f));
    CHECK(!dotr_rose_layers_poll(&o) && rendered==2);
    CHECK(!dotr_rose_layers_close(&o) && released==2);
    crystal_done();
    return 0;
}
