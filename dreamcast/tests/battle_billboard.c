/* Real B272 projection, sort, bank publication and texture lifecycle;
 * deterministic camera and controlled transfer/PVR endpoints. */
#include "../graphics/ready_texture_read.h"
static uint8_t pixels[49152] __attribute__((aligned(32)));
static unsigned reads, allocations, compiled, released;
volatile unsigned cases, failures;
#define CHECK(c) do { ++cases; if(!(c)) ++failures; } while(0)
static int step(dotr_vram_read_t *request,const char *path,size_t bytes,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t offset) {
    (void)request;
    unsigned i=reads/2;
    CHECK(i<2 && !strcmp(path,i?"/cd/UI/BATBLM1.PVR":"/cd/UI/BATBLM0.PVR"));
    CHECK(s->vram==pixels+32768*i && !offset && !e->offset && bytes==(32768u>>i));
    CHECK(e->logical_bytes==bytes && e->stored_bytes==bytes);
    return ++reads%2?-EAGAIN:0;
}
#define dotr_ready_texture_step step
#include "../graphics/battle_pool.c"

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    CHECK(w==128 && h==(128u>>allocations) && fmt==PVR_TXR_SURFACE_ARGB1555);
    CHECK(layout==PVR_TXR_SURFACE_TWIDDLED && !mip);
    s->vram=pixels+32768*allocations++;
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    (void)s;
    return PVR_TXRFMT_ARGB1555;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t l,int fmt,int w,int h,pvr_ptr_t ptr,pvr_filter_mode_t f) {
    CHECK(l==PVR_LIST_TR_POLY && fmt==PVR_TXRFMT_ARGB1555 && f==PVR_FILTER_BILINEAR);
    CHECK(w==128 && h==(128>>compiled) && ptr==pixels+32768*compiled);
    memset(c,0,sizeof(*c));
}
void pvr_poly_compile(pvr_poly_hdr_t *hdr,const pvr_poly_cxt_t *c) {
    CHECK(c->blend.dst==PVR_BLEND_ONE && c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(hdr,0x80+compiled++,sizeof(*hdr));
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(s->vram==pixels+32768*released++);
}
void dotr_vram_read_cancel(dotr_vram_read_t *read) { read->cancelled=1; }
int dotr_vram_read_poll(dotr_vram_read_t *read,dotr_vram_verify_t verify) {
    (void)verify;
    CHECK(read->cancelled);
    return -EAGAIN;
}
void S_I_P_IN(void *dest,void *scale,void *rot,void *pos) {
    (void)rot;
    CHECK(*(float *)scale==0.1f);
    float w=*(float *)pos;
    float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,100*w,80*w,10*w,w};
    memcpy(dest,m,sizeof(m));
}
static uint8_t storage[32+150*160] __attribute__((aligned(32)));
__attribute__((noinline)) int billboard_result(void) { return failures!=0; }
int main(void) {
    dotr_field_packet_buffer_t out={storage,sizeof(storage),32};
    for(unsigned i=0;i<2;++i) {
        CHECK(prepare_billboards(1)==-EAGAIN);
        CHECK(prepare_billboards(2)==-ESTALE);
        CHECK(dotr_battle_billboard_begin(&out,0,0)==-ESTALE);
    }
    CHECK(!prepare_billboards(1) && !prepare_billboards(1));
    CHECK(allocations==2 && compiled==2 && reads==4);
    dotr_battle_sprite_t s={.rect={32,33,31,31},.width=4,.height=4,.rgba={20,70,255,64},.position={2}};
    CHECK(!dotr_battle_billboard_begin(&out,5,7));
    CHECK(dotr_battle_pool_close()==-EBUSY);
    for(unsigned i=0;i<150;++i) {
        s.model_texture=i%2;
        s.rgba[0]=i%128;
        dotr_battle_sprite_record(&s);
    }
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==sizeof(storage));
    for(unsigned i=0;i<150;++i) {
        uint8_t *p=storage+32+160*i;
        unsigned n=149-i;
        pvr_vertex_t *v=(void *)(p+32);
        CHECK(*p==0x80+n%2);
        CHECK(v->x==93 && v->y==75 && v->z==0.5f);
        CHECK(v->argb==(0x80008cffu|((n%128)*2<<16)));
        CHECK(v->u==0.25f && v->v==33.0f/(n%2?64:128));
        CHECK(v[3].flags==PVR_CMD_VERTEX_EOL);
    }
    out.bytes=32;
    out.capacity=32+128;
    CHECK(!dotr_battle_billboard_begin(&out,0,0));
    dotr_battle_sprite_record(&s);
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && out.bytes==32);
    CHECK(!dotr_battle_billboard_begin(&out,0,0));
    dotr_battle_sprite_record(&s);
    CHECK(dotr_battle_pool_finish(-EIO)==-EIO && out.bytes==32);
    CHECK(!dotr_battle_billboard_begin(&out,0,0));
    s.model_texture=2;
    dotr_battle_sprite_record(&s);
    CHECK(dotr_battle_pool_finish(0)==-EINVAL && out.bytes==32);
    billboards.read.request=(void *)1;
    CHECK(dotr_battle_pool_close()==-EAGAIN && !released);
    billboards.read.request=NULL;
    CHECK(!dotr_battle_pool_close() && released==2);
    return billboard_result();
}
