/* Real controllers with deterministic camera, media and device endpoints. */
#include "../graphics/ready_texture_read.h"
#include <math.h>
volatile unsigned cases,failures,ticks,quads,peak_bytes,bad_line,member,views;
#define CHECK(x) do { ++cases; if(!(x)) { ++failures; if(!bad_line) bad_line=__LINE__; } } while(0)

static unsigned reads,allocs,releases;
volatile unsigned packet_digest;
static uint8_t textures[9][32] __attribute__((aligned(32)));
static int cold(dotr_vram_read_t *r,const char *path,size_t n,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t off) {
    (void)r;
    unsigned i=reads/2;
    const unsigned offset[]={0,4096,8192,24576,40960,57344,73728,77824,94208,110592};
    CHECK(i<9 && s->vram==textures[i] && !off && e->offset==offset[i] &&
          e->stored_bytes==offset[i+1]-offset[i] && e->logical_bytes==e->stored_bytes);
    CHECK(n==110592 && !strcmp(path,"/cd/UI/CRAIN.PVR"));
    return ++reads&1 ? -EAGAIN : 0;
}
#define dotr_ready_texture_step cold
#include "../graphics/battle_pool.c"
void dotr_vram_read_cancel(dotr_vram_read_t *r) { (void)r;CHECK(0); }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t v) {
    (void)r;(void)v;CHECK(0);return -EINVAL;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) { CHECK(s->vram); ++releases; }
int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    CHECK(allocs<9 && w==(allocs==6 ? 16 : allocs==0 ? 32 : allocs==2 || allocs>=4 ? 128 : 64) &&
          h==(allocs==1 ? 32 : allocs==3 || allocs==6 ? 128 : 64) && layout==PVR_TXR_SURFACE_TWIDDLED &&
          !mip && fmt==PVR_TXR_SURFACE_ARGB1555);
    s->vram=textures[allocs++];
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    (void)s;return PVR_TXRFMT_ARGB1555;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t list,int fmt,int w,int h,pvr_ptr_t ptr,pvr_filter_mode_t f) {
    CHECK(list==PVR_LIST_TR_POLY && fmt==PVR_TXRFMT_ARGB1555 && w*h>0 && ptr &&
          (f==PVR_FILTER_BILINEAR || (f==PVR_FILTER_NONE && (ptr==textures[0] || ptr==textures[4]))));
    memset(c,0,sizeof(*c));
}
extern int dotr_play_c022(void *,int),dotr_play_c026(void *,int),dotr_play_c027(void *,int);
int func_001A22C0(float v) { return (int)v; }
float Ex3d_GetLookVector(void *p) { memset(p,0,16);return 0; }
int SzView_GetCP(int view) { static float cp[4];CHECK(view==0);return (int)cp; }
int SzDuel_GetTurnOwner(void) { return 0; }
int SzEffect_IsCardStandby2(int id) { return id==0; }
int SzEffect_IsModelStandby2(int id) { return id==0; }
static int board_unit(int id) { return (unsigned)id<11 || (unsigned)(id-256)<11; }
int SzEffect_SetBusyFlag2(int id,int on) {
    CHECK((member==6 ? board_unit(id) : id==0) && (on==0 || on==1));
    return 0;
}
float SzEffect_GetRadius2(int id) { CHECK(id==0);return 24; }
int SzEffect_GetModelScale2(int id,float *v) { CHECK(id==0);v[0]=v[1]=v[2]=1;return 0; }
int SzEffect_SetModelScale2(int id,void *v) { CHECK(id==0 && v);return 0; }
int SzEffect_GetCardScale2(int id,void *v) { return SzEffect_GetModelScale2(id,v); }
int SzEffect_SetCardScale2(int id,int v) { CHECK(id==0 && v);return 0; }
int SzEffect_GetModelPos2(int id,void *v) { CHECK(id==0);memset(v,0,16);return 0; }
int SzEffect_SetModelPos2(int id,void *v) { CHECK(id==0 && v);return 0; }
int SzEffect_GetModelRotC2(int id,int v) { CHECK(id==0);memset((void *)v,0,16);return 0; }
int SzEffect_SetModelRotC2(int id,int v) { CHECK(id==0 && v);return 0; }
extern int dotr_play_c030(void *,int),dotr_play_c031(void *,int),dotr_play_c051(void *,int);
extern int dotr_play_c006(void *,int),dotr_play_c015(void *,int);
float func_001A6C60(float x) { return __builtin_sqrtf(x); }
void SzEffect_GetPos(int index,void *p) { CHECK(!index);memset(p,0,16); }
int SzEffect_GetCardRot2(int unit,void *p) { (void)unit;memset(p,0,16);return 0; }
int SzEffect_SetCardRot2(int unit,int p) { CHECK(!unit && p);return 0; }
int SzEffect_SetCardPos2(int unit,const void *p) { CHECK(!unit && p);return 0; }
int SzEffect_GetCardRgba2(int unit,uint8_t *p) { CHECK(board_unit(unit));memset(p,64,4);return 0; }
int SzEffect_SetCardRgba2(int unit,int p) { CHECK(!unit && p);return 0; }
static unsigned seed,target,polls;
static uint8_t work[0x8000] __attribute__((aligned(32)));
static uint8_t storage[384*1024] __attribute__((aligned(32)));
static float camera[4][4]={{128,0,0,0},{0,128,0,0},{0,64,0,0},{262144,262144,1280,128}};

void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    CHECK(list==PVR_LIST_TR_POLY);
    memset(c,0,sizeof(*c));
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(h,0x80,sizeof(*h));
}
void RhView_GetWorldScreenMatrix(void *m) { ++polls;memcpy(m,camera,64); }
void RhGeom_GetScaleRotXYZTransMatrix(void *m,void *s,void *r,void *t) {
    (void)m;(void)s;(void)r;(void)t;
}
void RhGeom_MulMatrix(void *m,void *other) { (void)m;(void)other; }
int SzEffect_GetTarget(void) { return target; }
int SzEffect_GetCardPos2(int id,void *p) { (void)id;memset(p,0,16);return 0; }
int SzDuel_GetUnitPos(int side,int unit,float *p) {
    (void)side;(void)unit;memset(p,0,16);return 0;
}
void func_00195108(void *p,int n) { memset(p,0,n); }
int func_0019A5C8(void) { seed=seed*1664525u+1013904223u;return seed>>1; }
float func_001A6898(float v) { return cosf(v); }
float func_001A6A88(float v) { return sinf(v); }
static void run(unsigned card,int life,int (*play)(void *,int)) {
    member=card;
    seed=1234;
    dotr_field_packet_buffer_t out={storage,sizeof storage,0};
    unsigned recipe=dotr_battle_pool_mask(card);
    CHECK(recipe && recipe!=dotr_battle_pool_mask(65536+card));
    CHECK(rain_ready(card)==(card==30));
    if(!rain_ready(card)) CHECK(dotr_battle_weather_begin(&out,0,0,card)==-ESTALE);
    int status;
    while((status=prepare_rain(1,card))==-EAGAIN) {
        CHECK(!rain_ready(card));
        CHECK(prepare_rain(2,card)==-ESTALE);
        CHECK(prepare_rain(1,card==22 ? 26 : 22)==-EBUSY);
    }
    CHECK(!status && rain_ready(card));
    unsigned start=quads;
    for(int i=0;i<=life;++i) {
        ++ticks;
        out.bytes=0;
        CHECK(!dotr_battle_weather_begin(&out,1728,1824,card));
        int cue=(card==31 && i==38) || (card==51 && i>=20 && i<34);
        CHECK(play(work,i ? -1 : 0)==(i==life ? 8 : cue ? 2 : 0));
        unsigned n=pool.count;
        quads+=n;
        for(unsigned j=0;j<n;++j) {
            pvr_vertex_t *v=(void *)(storage+j*128);
            unsigned kind=v[1].oargb;
            CHECK(kind<=11 && ((card==6 && (kind==9 || kind==10)) ||
                  (card==15 && (kind==4 || kind==11)) || (card==22 && (kind==0 || kind==4)) ||
                  (card==26 && (kind==1 || kind==2)) || (card==27 && (kind==1 || kind==3)) ||
                  (card==30 && kind==2) || (card==31 && (kind==6 || kind==7)) ||
                  (card==51 && (kind==5 || kind==8))));
            views|=1u<<kind;
            CHECK(v[0].flags==PVR_CMD_VERTEX && v[3].flags==PVR_CMD_VERTEX_EOL);
            CHECK(v[0].argb==v[1].argb && v[2].argb==v[3].argb);
            CHECK(v[0].z==(card==26 || (card==6 && v[0].v!=v[1].v) ? 1.f : 1.f/128));
            if(card==30) CHECK(v[0].v==63.f/64 && v[1].v==0 && v[2].u==127.f/128);
            if(card==31) CHECK(v[0].v==1.f/64 && v[3].v==1 && v[0].u==(kind==7 ? .5f : 0));
            if((card==27 && kind==1) || card==31) {
                CHECK(j+2<n && !memcmp(v,v+4,128) && !memcmp(v,v+8,128));
                j+=2;
            }
        }
        CHECK(!dotr_battle_pool_finish(0));
        CHECK(!n ? !out.bytes : out.bytes>=32+n*128);
        if(out.bytes>peak_bytes) peak_bytes=out.bytes;
        unsigned hash=packet_digest;
        for(unsigned j=0;j<out.bytes;j+=4) {
            uint32_t word;
            memcpy(&word,storage+j,4);
            hash=(hash^word)*16777619u;
        }
        packet_digest=hash;
        if(failures) break;
    }
    CHECK(quads>start);
}

__attribute__((noinline)) int rain_result(void) { return failures!=0; }
int main(void) {
    run(22,68,dotr_play_c022);
    run(26,126,dotr_play_c026);
    run(27,44,dotr_play_c027);
    run(30,38,dotr_play_c030);
    run(51,36,dotr_play_c051);
    run(31,44,dotr_play_c031);
    CHECK(views==511 && reads==12 && allocs==6 && packet_digest==1528474176u);
    run(6,162,dotr_play_c006);
    run(15,166,dotr_play_c015);
    CHECK(views==4095 && reads==18 && allocs==9);
    dotr_field_packet_buffer_t out={storage,288,32};
    dotr_rain_tint_t tint={{128,64,0,80},{128,64,0,0}};
    float q[16]={0,0,0,0,10,0,0,0,0,10,0,0,10,10,0,0},depth=0;
    CHECK(!dotr_battle_weather_begin(&out,0,0,27));
    dotr_practice_c027_glow(q,*camera,&tint,&depth,0);
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && out.bytes==32 && depth==128);
    CHECK(!dotr_battle_weather_begin(&out,0,0,22));
    dotr_practice_c026_ring(q,*camera,&tint,&depth,0);
    CHECK(dotr_battle_pool_finish(0)==-EINVAL && out.bytes==32);
    CHECK(!close_rain() && releases==9 && !rain_ready(27));
    return rain_result();
}
