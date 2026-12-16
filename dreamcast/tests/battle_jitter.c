/* SH-4 simulator: actual pool, shared transform, order and packet writer.
 * Controlled camera, rotations and precompiled material identities. */
#include "../graphics/ready_texture_read.h"
static unsigned reads, allocations, compiled;
static uint8_t texture[16384] __attribute__((aligned(32)));
static uint8_t dark[16384] __attribute__((aligned(32)));
static uint8_t smoke[32768] __attribute__((aligned(32)));
static uint8_t sway_pixels[49152] __attribute__((aligned(32)));
static int cold_step(dotr_vram_read_t *request, const char *path, size_t bytes,
                     const dotr_model_extent_t *extent, pvr_txr_surface_t *surface, size_t offset) {
    (void)request;
    if(!strcmp(path,"/cd/UI/BATSWAY.PVR")) {
        unsigned i=(reads-6)/2;
        if(i>=3 || bytes!=49152 || offset || extent->offset!=16384*i ||
           extent->logical_bytes!=16384 || surface->vram!=sway_pixels+16384*i) return -EINVAL;
        return ++reads%2?-EAGAIN:0;
    }
    if(surface->vram==dark) {
        if(strcmp(path,"/cd/UI/BATDARK.PVR") || bytes!=sizeof(dark) || offset ||
           extent->logical_bytes!=bytes) return -EINVAL;
        return ++reads==5 ? -EAGAIN : 0;
    }
    if(surface->vram==smoke) {
        if(strcmp(path,"/cd/UI/BATSMOKE.PVR") || bytes!=sizeof(smoke) || offset ||
           extent->logical_bytes!=bytes) return -EINVAL;
        return ++reads==3 ? -EAGAIN : 0;
    }
    if (strcmp(path,"/cd/UI/BATPOOL.PVR") || bytes!=sizeof(texture) || offset ||
        extent->logical_bytes!=bytes || surface->vram!=texture) return -EINVAL;
    return ++reads==1 ? -EAGAIN : 0;
}
#define dotr_ready_texture_step cold_step
#include "../graphics/battle_pool.c"
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    (void)list;
    memset(c,0,sizeof(*c));
}
#include "dreamcast/campaign_effect_draw.h"

static uint8_t storage[96*1024] __attribute__((aligned(32)));
static int8_t samples[256];
static float table[91];
volatile unsigned cases, failures;
static unsigned rotations, spins, axes=3;
#define CHECK(expr) do { ++cases; if (!(expr)) ++failures; } while (0)

int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h,
        pvr_txr_surface_format_t fmt, pvr_txr_surface_layout_t layout, bool mip) {
    if(w==128 && fmt==PVR_TXR_SURFACE_ARGB1555) {
        CHECK(h==64 && layout==PVR_TXR_SURFACE_TWIDDLED && !mip && allocations>=3 && allocations<6);
        s->vram=sway_pixels+16384*(allocations++-3);
        return 0;
    }
    CHECK(((w==128 && fmt==PVR_TXR_SURFACE_ARGB4444) ||
           (w==256 && fmt==PVR_TXR_SURFACE_ARGB1555)) &&
          h==64 && layout==PVR_TXR_SURFACE_TWIDDLED && !mip);
    ++allocations;
    s->vram=w==128 ? (s==&pool.dark ? dark : texture) : smoke;
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    return s->vram==texture || s->vram==dark ? PVR_TXRFMT_ARGB4444 : PVR_TXRFMT_ARGB1555;
}
#define CONTEXT(kind) \
void pvr_##kind##_cxt_txr(pvr_##kind##_cxt_t *c,pvr_list_t list,int fmt,int w,int h, \
                          pvr_ptr_t address,pvr_filter_mode_t filter) { \
    CHECK(list==PVR_LIST_TR_POLY && h==64 && filter==PVR_FILTER_BILINEAR); \
    CHECK((w==256 && address==smoke && fmt==PVR_TXRFMT_ARGB1555) || \
          (compiled>=6 && w==128 && address==sway_pixels+16384*(compiled-6) && fmt==PVR_TXRFMT_ARGB1555) || \
          (w==128 && address==dark && fmt==PVR_TXRFMT_ARGB4444) || \
          ((w==64 || w==128) && (address==texture || address==texture+8192) && fmt==PVR_TXRFMT_ARGB4444)); \
    memset(c,0,sizeof(*c)); \
} \
void pvr_##kind##_compile(pvr_##kind##_hdr_t *hdr,const pvr_##kind##_cxt_t *c) { \
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE); \
    memset(hdr,0x80,sizeof(*hdr)); \
    ++compiled; \
}
CONTEXT(sprite)
CONTEXT(poly)

float Ex3d_GetLookVector(void *out) {
    memcpy(out,(int32_t[]){360,-540,0,0},16);
    return 0;
}
int32_t MATRIX_XYZ_ININ_4(uint8_t *rows,void *angles,int32_t axis,int32_t unit) {
    (void)rows;
    int32_t *a=angles;
    CHECK(axis==(int)(axes-1-rotations%axes) && a[0]==-2 && a[1]==3 && a[2]==37 && unit==(int)table);
    ++rotations;
    return 0;
}
int MATRIX_XYZ_ININ33(void *row,void *angles,int axis,int unit) {
    CHECK(axis==0 && ((int32_t *)angles)[1]==41 && unit==(int)table);
    if(axes==2) CHECK(((float *)row)[2]==2);
    ((float *)row)[2]=axes==2 ? 3 : -500;
    ++spins;
    return 0;
}
void S_I_P_IN(void *matrix,void *scale,void *rot,void *pos) {
    CHECK(!rot && ((float *)scale)[0]==0.1f);
    float w=((float *)pos)[2];
    memcpy(matrix,(float[4][4]){{1,0,0,0},{0,1,0,0},{0,0,1,0},{100,80,10,w}},64);
}

__attribute__((noinline)) int jitter_result(void) { return failures!=0; }
int main(void) {
    dotr_field_packet_buffer_t out={storage,sizeof(storage),32};
    dotr_battle_jitter_t d={.sine=table,.samples=samples,.origin={0,0,1,1},
        .half=8,.scale=2,.spin=41,.tilt=37,.rgba={64,128,255,32},.count=1};
    CHECK(dotr_battle_jitter_selector(65536+515) && !dotr_battle_jitter_selector(515));
    CHECK(!dotr_battle_jitter_selector(65536+280) && !dotr_battle_jitter_selector(131072+515));
    CHECK(dotr_battle_jitter_begin(&out,0,0)==-ESTALE);
    const unsigned cells_only=dotr_battle_pool_mask(65536+517);
    const unsigned both=dotr_battle_pool_mask(65536+38);
    CHECK(cells_only==1 && both==3 && dotr_battle_pool_mask(65536+356)==both);
    const unsigned extra=dotr_battle_pool_mask(65536+350);
    CHECK(!dotr_battle_pool_mask(38) && extra==9 && dotr_battle_pool_mask(65536+538)==1);
    CHECK(dotr_battle_pool_service(1,cells_only)==-EAGAIN && !pool.ready && !compiled);
    CHECK(dotr_battle_jitter_begin(&out,0,0)==-ESTALE);
    CHECK(dotr_battle_pool_service(2,cells_only)==-ESTALE);
    CHECK(!dotr_battle_pool_service(1,cells_only) && pool.ready && compiled==4);
    CHECK(!dotr_battle_pool_service(1,cells_only) && reads==2 && allocations==1 && compiled==4);
    memset(pool.materials,0x11,32);
    memset(pool.materials+1,0x22,32);
    for (unsigned i=0; i<16; ++i) {
        d.frame=i&7;
        d.turn=i<8 ? 0 : 5;
        out.bytes=32;
        CHECK(!dotr_battle_jitter_begin(&out,5,4));
        CHECK(dotr_battle_pool_begin(&out,0,0)==-EBUSY);
        dotr_battle_jitter_emit(&d);
        CHECK(!dotr_battle_pool_finish(0) && out.bytes==192);
        pvr_vertex_t *v=(void *)(storage+64);
        CHECK(v->x==87 && v->y==84 && v->z==1 && v->argb==0x4080ffff);
        CHECK(v[3].flags==PVR_CMD_VERTEX_EOL && v[2].flags==PVR_CMD_VERTEX);
        for (unsigned j=0; j<4; ++j) {
            unsigned u=i<8 ? j%2 : j<2;
            unsigned y=i<8 ? j/2 : j%2;
            CHECK(v[j].u*128==(i%4)*32+31*u && v[j].v*64==1+(i%8)/4*32+31*y);
        }
    }
    out.bytes=0;
    CHECK(!dotr_battle_jitter_begin(&out,0,0));
    d.count=10;
    rotations=spins=0;
    dotr_battle_jitter_emit(&d);
    CHECK(rotations==3 && spins==10);
    d.count=1;
    d.additive=1;
    dotr_battle_jitter_emit(&d);
    d.origin[2]=2;
    d.additive=0;
    dotr_battle_jitter_emit(&d);
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==12*128+3*32);
    CHECK(storage[0]==0x11 && storage[160]==0x22 && storage[320]==0x11);
    CHECK(((pvr_vertex_t *)(storage+32))->z==0.5f);
    out.bytes=32;
    out.capacity=32+128;
    CHECK(!dotr_battle_jitter_begin(&out,0,0));
    dotr_battle_jitter_emit(&d);
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && out.bytes==32);
    out.capacity=sizeof(storage);
    d.count=6;
    CHECK(!dotr_battle_jitter_begin(&out,0,0));
    for (unsigned n=0; n<110; ++n) dotr_battle_jitter_emit(&d);
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==64+660*128);
    out.bytes=0;
    CHECK(!dotr_battle_jitter_begin(&out,0,0));
    for (unsigned n=0; n<118; ++n) dotr_battle_jitter_emit(&d);
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && out.bytes==0);
    CHECK(!dotr_battle_pool_begin(&out,0,0));
    dotr_battle_jitter_emit(&d);
    CHECK(dotr_battle_pool_finish(0)==-EINVAL && out.bytes==0);
    axes=2;
    rotations=spins=0;
    d.pattern=DOTR_JITTER_CLOUD;
    d.frame=0;
    d.count=2;
    samples[180]=samples[181]=20;
    CHECK(!dotr_battle_jitter_begin(&out,0,0));
    dotr_battle_jitter_emit(&d);
    CHECK(rotations==2 && spins==2);
    d.count=1;
    d.turn=0;
    d.pattern=DOTR_JITTER_ROW;
    d.origin[2]=3;
    dotr_battle_jitter_emit(&d);
    d.pattern=DOTR_JITTER_FRONT_ROW;
    dotr_battle_jitter_emit(&d);
    CHECK(rotations==6 && spins==2);
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==32+4*128);
    const pvr_vertex_t *v=(void *)(storage+32);
    CHECK(v[0].z==1.f/3 && v[4].z==0.5f && v[8].z==0.5f && v[12].z==1);
    CHECK(v[4].u==0 && v[8].u==31.f/128); /* reverse equal keys */
    CHECK(dotr_battle_pool_service(1,both)==-EAGAIN && !pool.smoke_ready);
    CHECK(!dotr_battle_pool_service(1,both) && pool.smoke_ready && allocations==2);
    CHECK(!dotr_battle_pool_service(1,both) && reads==4 && compiled==5);
    axes=3;
    rotations=0;
    d.pattern=DOTR_JITTER_SMOKE;
    d.additive=1;
    for(unsigned i=0;i<8;++i) {
        out.bytes=0;
        d.frame=i;
        CHECK(!dotr_battle_jitter_begin(&out,0,0));
        dotr_battle_jitter_emit(&d);
        CHECK(!dotr_battle_pool_finish(0) && out.bytes==160 && storage[0]==0x80);
        CHECK(v[0].u==i*0.125f && v[3].u==(i+1)*0.125f && v[0].v==0 && v[3].v==1);
    }
    CHECK(dotr_battle_pool_service(1,both|extra)==-EINVAL);
    CHECK(dotr_battle_pool_service(1,extra)==-EAGAIN && !pool.dark_ready);
    axes=2;
    rotations=spins=0;
    out.bytes=0;
    d.pattern=DOTR_JITTER_DARK_ROW;
    d.count=4;
    d.turn=0xe4;
    d.additive=d.frame=0;
    CHECK(!dotr_battle_jitter_begin(&out,0,0));
    dotr_battle_jitter_emit(&d);
    CHECK(dotr_battle_pool_finish(0)==-EINVAL && !out.bytes);
    CHECK(!dotr_battle_pool_service(1,extra) && pool.dark_ready && allocations==3);
    CHECK(!dotr_battle_pool_service(1,extra) && reads==6 && compiled==6);
    CHECK(!dotr_battle_jitter_begin(&out,0,0));
    dotr_battle_jitter_emit(&d);
    d.pattern=DOTR_JITTER_BACK_ROW;
    d.count=6;
    dotr_battle_jitter_emit(&d);
    CHECK(rotations==4 && !spins && pool.count==10);
    CHECK(pool.keys[0]==3 && pool.keys[4]==DOTR_EFFECT_LAST_OT_KEY);
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==64+10*128);
    CHECK(storage[0]==0x11 && v[0].z==1.f/3 && storage[32+6*128]==0x80);
    const unsigned corner[4][4]={{0,1,2,3},{2,0,3,1},{1,3,0,2},{1,0,3,2}};
    const pvr_vertex_t *row=(void *)(storage+64+6*128);
    for(unsigned i=0;i<16;++i) {
        unsigned k=corner[3-i/4][i%4]; /* reverse equal keys */
        CHECK(row[i].u*128==31*(k&1) && row[i].v*64==1+31*(k>>1));
    }
    CHECK(dotr_battle_sway_begin(&out,0,0)==-ESTALE);
    for(unsigned i=0;i<3;++i)
        CHECK(dotr_battle_pool_service(1,DOTR_POOL_SWAY)==-EAGAIN);
    CHECK(!dotr_battle_pool_service(1,DOTR_POOL_SWAY) && compiled==9 && reads==12);
    axes=1;
    rotations=0;
    d.additive=1;
    d.turn=0;
    out.bytes=0;
    CHECK(!dotr_battle_sway_begin(&out,0,0));
    for(unsigned i=0;i<3;++i) {
        d.pattern=DOTR_JITTER_SWAY0+i;
        d.count=i==0?6:i==1?18:12;
        dotr_battle_jitter_emit(&d);
        CHECK(pool.count && pool.kinds[pool.count-1]==i);
    }
    CHECK(pool.count==36 && rotations==3 && !spins);
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==36*128+96);
    CHECK(!dotr_battle_jitter_begin(&out,0,0));
    dotr_battle_jitter_emit(&d);
    CHECK(dotr_battle_pool_finish(0)==-EINVAL);
    return jitter_result();
}
