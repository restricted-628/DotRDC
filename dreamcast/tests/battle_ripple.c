/* Exercise the actual renderer with a controlled camera and VRAM owner. */
#include "../graphics/ready_texture_read.h"
static uint8_t tx[65536] __attribute__((aligned(32)));
static unsigned allocations, reads, polys, sprites;
volatile unsigned cases, failures;
#define CHECK(expr) do { ++cases; if(!(expr)) ++failures; } while(0)
static int band(dotr_vram_read_t *r,const char *path,size_t bytes,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t offset) {
    (void)r;
    CHECK(!strcmp(path,"/cd/UI/BATRIP.PVR") && bytes==sizeof(tx) && !offset);
    CHECK(e->offset==(reads<2?0:16384*(reads/2+1)) && s->vram==tx+e->offset);
    CHECK(e->logical_bytes==e->stored_bytes && e->stored_bytes==(reads<2?32768:16384));
    return ++reads&1 ? -EAGAIN : 0;
}
#define dotr_ready_texture_step band
#include "../graphics/battle_pool.c"
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    (void)list;
    memset(c,0,sizeof(*c));
}

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    CHECK(w==128 && h==(allocations?64:128) && fmt==PVR_TXR_SURFACE_ARGB4444 &&
          layout==PVR_TXR_SURFACE_TWIDDLED && !mip);
    s->vram=tx+(allocations?16384*(allocations+1):0);
    ++allocations;
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    (void)s;
    return PVR_TXRFMT_ARGB4444;
}
#define CONTEXT(kind) \
void pvr_##kind##_cxt_txr(pvr_##kind##_cxt_t *c,pvr_list_t list,int fmt,int w,int h, \
                          pvr_ptr_t ptr,pvr_filter_mode_t filter) { \
    CHECK(list==PVR_LIST_TR_POLY && fmt==PVR_TXRFMT_ARGB4444 && w==128 && filter==PVR_FILTER_BILINEAR); \
    CHECK((!polys && h==128 && ptr==tx) || (polys && h==64 && ptr==tx+(sprites?49152:32768))); \
    memset(c,0,sizeof(*c)); \
}
CONTEXT(poly)
CONTEXT(sprite)
void pvr_poly_compile(pvr_poly_hdr_t *hdr,const pvr_poly_cxt_t *c) {
    CHECK(c->txr.uv_clamp==PVR_UVCLAMP_NONE && c->blend.dst==PVR_BLEND_INVSRCALPHA);
    memset(hdr,0x80,sizeof(*hdr));
    ++polys;
}
void pvr_sprite_compile(pvr_sprite_hdr_t *hdr,const pvr_sprite_cxt_t *c) {
    CHECK(c->txr.uv_clamp==PVR_UVCLAMP_UV);
    CHECK(c->blend.dst==(sprites==2?PVR_BLEND_INVSRCALPHA:PVR_BLEND_ONE));
    memset(hdr,++sprites,sizeof(*hdr));
}

static uint8_t storage[65536] __attribute__((aligned(32)));
static float grid[17][17][4];
__attribute__((noinline)) int ripple_result(void) { return failures!=0; }
int main(void) {
    dotr_field_packet_buffer_t out={storage,sizeof(storage),32};
    CHECK(dotr_battle_ripple_begin(&out,0,0)==-ESTALE);
    for(unsigned i=0;i<3;++i) {
        CHECK(dotr_battle_pool_service(1,DOTR_POOL_RIPPLE)==-EAGAIN);
        CHECK(dotr_battle_pool_service(2,DOTR_POOL_RIPPLE)==-ESTALE);
        CHECK(dotr_battle_ripple_begin(&out,0,0)==-ESTALE);
    }
    CHECK(!dotr_battle_pool_service(1,DOTR_POOL_RIPPLE));
    CHECK(!dotr_battle_pool_service(1,DOTR_POOL_RIPPLE));
    CHECK(allocations==3 && reads==6 && polys==1 && sprites==3);
    float m[4][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0},{100,80,10,1}};
    for(unsigned k=0;k<=16;++k) for(unsigned j=0;j<=16;++j) {
        grid[k][j][0]=j;
        grid[k][j][1]=k;
        grid[k][j][3]=1;
    }
    uint32_t color=DOTR_RIPPLE_RGBA(255,20,40,150);
    float p[2][4]={{2.03125f,4,1,0},{6,8,1,0}};
    CHECK(!dotr_battle_ripple_begin(&out,5,4));
    CHECK(dotr_battle_ripple_begin(&out,0,0)==-EBUSY);
    dotr_ripple_sprite(p,m,0,0,DOTR_RIPPLE_PUFF,color);
    dotr_ripple_grid(grid,m,-0.25f,color);
    dotr_ripple_sprite(p,m,96,32,DOTR_RIPPLE_DARK,color);
    m[3][3]=5;
    dotr_ripple_sprite(p,m,32,0,DOTR_RIPPLE_SPARK,color);
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==32+3*96+32+256*128);
    CHECK(storage[32]==2 && storage[128]==3 && storage[224]==0x80 && storage[out.bytes-96]==1);
    const packet_t *dark=(void *)(storage+128);
    CHECK(dark->header.argb==0xffff2850 && __builtin_fabsf(dark->sprite.bx-97.03125f)<.001f && dark->sprite.by==80);
    CHECK(dark->sprite.auv==PVR_PACK_16BIT_UV(0.75f,1.f));
    const pvr_vertex_t *v=(void *)(storage+256);
    for(unsigned i=0;i<256;++i) for(unsigned j=0;j<4;++j) {
        unsigned k=(255-i)/16+j/2, col=(255-i)%16+j%2;
        const pvr_vertex_t *point=v+4*i+j;
        CHECK(point->x==95+col && point->y==76+k && point->z==1.f);
        CHECK(point->u==k/16.f-0.25f && point->v==col/16.f);
        CHECK(point->argb==(0xff2850u | gain((16-k)*150/16)<<24));
        CHECK(point->flags==(j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
    }
    out.bytes=0;
    m[3][3]=1;
    grid[8][8][2]=-20;
    CHECK(!dotr_battle_ripple_begin(&out,0,0));
    dotr_ripple_grid(grid,m,0,color);
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==32+252*128);
    out.bytes=0;
    out.capacity=252*128;
    CHECK(!dotr_battle_ripple_begin(&out,0,0));
    dotr_ripple_grid(grid,m,0,color);
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && !out.bytes);
    CHECK(!dotr_battle_ripple_begin(&out,0,0));
    dotr_ripple_sprite(p,m,128,32,DOTR_RIPPLE_DARK,color);
    CHECK(dotr_battle_pool_finish(0)==-EINVAL && !out.bytes);
    CHECK(!dotr_battle_ripple_begin(&out,0,0));
    dotr_ripple_sprite(p,m,0,0,DOTR_RIPPLE_PUFF,color);
    CHECK(dotr_battle_pool_finish(-EIO)==-EIO && !out.bytes);
    /* Force both radix digits, multiple ties and saturation at key 4094.
     * Keep projected corners identical so depth is the only sort input. */
    static const unsigned depth[]={63,257,64,5000,1,4094,257,64,2};
    static const unsigned order[]={5,3,6,1,7,2,0,8,4};
    CHECK(!dotr_battle_ripple_begin(&out,0,0));
    for(unsigned i=0;i<9;++i) {
        float z=depth[i];
        float view[4][4]={{z,0,0,0},{0,z,0,0},{0,0,z,0},{0,0,0,z}};
        dotr_ripple_sprite(p,view,0,0,DOTR_RIPPLE_PUFF,DOTR_RIPPLE_RGBA(i,0,0,64));
    }
    CHECK(!dotr_battle_pool_finish(0) && out.bytes==9*96);
    const packet_t *batch=(void *)storage;
    for(unsigned i=0;i<9;++i) {
        CHECK(batch[i].header.argb==(0x80000000u|(order[i]<<17)));
        CHECK(batch[i].sprite.az==1.f/depth[order[i]]);
    }
    return ripple_result();
}
