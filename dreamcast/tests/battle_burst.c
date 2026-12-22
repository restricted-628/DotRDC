/* Real burst packet path with controlled disc and TA endpoints. */
#include "../graphics/ready_texture_read.h"
static uint8_t pixels[7][32768] __attribute__((aligned(32)));
static unsigned reads,allocated,released,compiled;
volatile unsigned cases, failures, first;
#define CHECK(e) do { ++cases; if(!(e)) { if(!failures)first=__LINE__; ++failures; } } while(0)
static int step(dotr_vram_read_t *r,const char *path,size_t bytes,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t offset) {
    (void)r;
    const unsigned starts[]={0,16384,32768,65536,98304,104448,137216,169984};
    unsigned i=reads/2;
    CHECK(i<7 && !strcmp(path,"/cd/UI/BATBURST.PVR") && bytes==169984);
    CHECK(s->vram==pixels[i] && !offset && e->offset==starts[i]);
    CHECK(e->logical_bytes==starts[i+1]-starts[i] && e->stored_bytes==e->logical_bytes);
    return ++reads&1 ? -EAGAIN : 0;
}
#define dotr_ready_texture_step step
#include "../graphics/battle_pool.c"
int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    unsigned i=allocated++;
    CHECK(i<7 && w==128 && !mip && h==(i<2?64:128));
    CHECK(fmt==(i==4||i==5 ? PVR_TXR_SURFACE_ARGB1555 : PVR_TXR_SURFACE_ARGB4444));
    CHECK(layout==(i==4 ? PVR_TXR_SURFACE_VQ : PVR_TXR_SURFACE_TWIDDLED));
    s->vram=pixels[i];
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) { CHECK(s->vram==pixels[released++]); }
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) { (void)s;return 0; }
void pvr_sprite_cxt_txr(pvr_sprite_cxt_t *c,pvr_list_t l,int f,int w,int h,
                        pvr_ptr_t a,pvr_filter_mode_t filter) {
    (void)f;(void)h;
    CHECK(l==PVR_LIST_TR_POLY && w==128 && filter==PVR_FILTER_BILINEAR && a==pixels[compiled/2]);
    memset(c,0,sizeof(*c));
}
void pvr_sprite_compile(pvr_sprite_hdr_t *h,const pvr_sprite_cxt_t *c) {
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE && c->blend.src==PVR_BLEND_SRCALPHA);
    CHECK(c->blend.dst==(compiled&1 ? PVR_BLEND_ONE : PVR_BLEND_INVSRCALPHA));
    memset(h,++compiled,sizeof(*h));
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { r->cancelled=1; }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t v) {
    (void)v; CHECK(r->cancelled); return -EAGAIN;
}
enum { COUNT=2016 };
static uint8_t buf[64+COUNT*96] __attribute__((aligned(32)));
static uint16_t keys[COUNT],order[COUNT];
__attribute__((noinline)) int burst_packet_result(void) { return failures!=0; }
int main(void) {
    const unsigned codes[]={261,643,587,100,141,599};
    dotr_field_packet_buffer_t out={buf,sizeof(buf)-32,32};
    for(unsigned n=0;n<6;n++) {
        unsigned id=65536+codes[n];
        const uint8_t *slots=burst_slots(dotr_battle_pool_mask(id));
        int rc;
        while((rc=prepare_burst(1,slots))==-EAGAIN) {
            CHECK(prepare_burst(2,slots)==-ESTALE);
            CHECK(dotr_battle_burst_begin(&out,0,0,id)==-ESTALE);
            if(reads==1) CHECK(prepare_burst(1,burst_slots(DOTR_POOL_TWIN))==-EBUSY);
        }
        CHECK(!rc && !dotr_battle_burst_begin(&out,0,0,id));
        CHECK(!dotr_battle_pool_finish(0));
    }
    CHECK(reads==14 && allocated==7 && compiled==14);
    CHECK(dotr_battle_burst_begin(&out,0,0,261)==-EINVAL);
    memset(buf,0x77,sizeof(buf));
    CHECK(!dotr_battle_burst_begin(&out,8,4,65536+261));
    CHECK(dotr_battle_pool_close()==-EBUSY);
    dotr_burst_t s={.c={128,1,2,64},.u0=512,.v0=0,.u1=1024,.v1=512};

    _Alignas(16) float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    float a[3]={10,20,100},b[3]={12,25,100};
    dotr_battle_burst(&s,a,a,m,0);
    CHECK(!pool.count);
    for(unsigned i=0;i<COUNT;++i) {
        unsigned w=1+(i*23)%130;
        m[15]=w;
        m[0]=m[5]=m[10]=w;
        a[0]=10+i;b[0]=12+i;
        s.sheet=i&1;s.additive=(i>>1)&1;
        keys[i]=i%73?w:0;
        dotr_battle_burst(&s,a,b,m,!keys[i]);
    }
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==32+96*COUNT);
    CHECK(buf[31]==0x77 && buf[out.bytes]==0x77);
    dotr_effect_order(keys,COUNT,order);
    packet_t *p=(void *)(buf+32);
    for(unsigned i=0;i<COUNT;++i) {
        int j=order[i];
        CHECK(p[i].header.argb==0x80ff0204 && *(uint8_t *)&p[i]==1+2*(j&1)+((j>>1)&1));
        /* Match the original multiply-by-reciprocal before truncation:
         * a non-power-of-two W can move a boundary down one subpixel. */
        float w=1+(j*23)%130, inv=1.f/w;
        CHECK(p[i].sprite.bx==(int)((10+j)*w*inv*16)/16.f-8 &&
              p[i].sprite.cy==(int)(20*w*inv*16)/16.f-4 &&
              p[i].sprite.ay==(int)(25*w*inv*16)/16.f-4);
        CHECK(p[i].sprite.bz==(keys[j]?1.f/keys[j]:1.f));
        CHECK(p[i].sprite.auv==PVR_PACK_16BIT_UV(.25f,.5f));
    }
    CHECK(!dotr_battle_burst_begin(&out,0,0,65536+261));
    dotr_battle_burst(&s,a,b,m,0);
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && out.bytes==out.capacity);
    CHECK(!close_burst() && released==7);
    return burst_packet_result();
}
