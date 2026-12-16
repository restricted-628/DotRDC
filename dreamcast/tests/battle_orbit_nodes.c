/* Full entry-to-return controls for the orbit controllers, with the
 * original objects as a packet oracle and a controlled parallel camera. */
#include "../graphics/ready_texture_read.h"
static unsigned reads,allocs,releases;
volatile unsigned cases, failures, ticks, quads, peak, bad_tick, bad_line, member;
#define CHECK(x) do { ++cases; if(!(x)) { if(!failures) {bad_tick=ticks;bad_line=__LINE__;} ++failures; } } while(0)
/* Opaque address tokens. The simulated transfer never touches pixels. */
static uint8_t textures[15][32] __attribute__((aligned(32)));
enum { ORBIT_LIMIT=2304 };
static int cold(dotr_vram_read_t *r,const char *path,size_t n,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t off) {
    (void)r;
    unsigned i=reads/2;
    const unsigned offsets[]={0,0,32768,49152,0,65536,81920,0,114688,98304,
                              0,24576,16384,40960,57344};
    CHECK(i<15 && s->vram==textures[i] && !off && e->offset==offsets[i]);
    CHECK(n==(i>=10 ? 65536 : i==1 || i==4 || i==7 ? 16384 : 131072) &&
          e->stored_bytes==(i==12 || i==14 ? 8192 : i?16384:32768) &&
          e->logical_bytes==e->stored_bytes);
    CHECK(!strcmp(path,i==1?"/cd/UI/BATDARK.PVR":i==4?"/cd/UI/BATPOOL.PVR":
                       i==7?"/cd/UI/BATBLM1.PVR":i>=10?"/cd/UI/BATRAD.PVR":"/cd/UI/BATORBIT.PVR"));
    return ++reads&1 ? -EAGAIN : 0;
}
#define dotr_ready_texture_step cold
#include "../graphics/battle_pool.c"
void dotr_vram_read_cancel(dotr_vram_read_t *r) { (void)r;CHECK(0); }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t v) {
    (void)r;(void)v;CHECK(0);return -EINVAL;
}
int func_001A22C0(float v) { return (int)v; }
float func_001A6A88(float v) { CHECK(0);return v; } /* Default FPSCR selects the LUT. */
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    CHECK(list==PVR_LIST_TR_POLY);
    memset(c,0,sizeof(*c));
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) { CHECK(s->vram); ++releases; }
int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    CHECK(allocs<15 && w==(allocs==11?64:allocs==12?32:128) &&
          h==(allocs==14 ? 32 : !allocs || allocs==11 || allocs==12 ? 128 : 64) &&
          layout==PVR_TXR_SURFACE_TWIDDLED && !mip);
    CHECK(fmt==(allocs==2 || (allocs>=7 && allocs!=14)?PVR_TXR_SURFACE_ARGB1555:PVR_TXR_SURFACE_ARGB4444));
    s->vram=textures[allocs++];
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    return s->vram==textures[2] || ((uint8_t *)s->vram>=textures[7] && s->vram!=textures[14])?PVR_TXRFMT_ARGB1555:PVR_TXRFMT_ARGB4444;
}
static void *address;
static int side;
#define CONTEXT(kind) \
void pvr_##kind##_cxt_txr(pvr_##kind##_cxt_t *c,pvr_list_t l,int f,int w,int h, \
                          pvr_ptr_t a,pvr_filter_mode_t filter) { \
    (void)f;(void)h;CHECK(l==PVR_LIST_TR_POLY && filter==PVR_FILTER_BILINEAR); \
    address=a;side=w;memset(c,0,sizeof(*c)); \
}
CONTEXT(sprite)
CONTEXT(poly)
void pvr_sprite_compile(pvr_sprite_hdr_t *h,const pvr_sprite_cxt_t *c) {
    (void)c;memset(h,0x80,sizeof(*h));
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE && c->blend.src==PVR_BLEND_SRCALPHA);
    if(h==&orbits.ring) CHECK(c->blend.dst==PVR_BLEND_ONE && c->gen.shading==PVR_SHADE_GOURAUD);
    else CHECK(side==(address==textures[11]?64:address==textures[12]?32:128) &&
               address && c->txr.uv_clamp==PVR_UVCLAMP_UV);
    memset(h,0x80,sizeof(*h));
}
static unsigned seed;
static float origin[4];
static float camera[4][4]={{128,0,0,0},{0,128,0,0},{0,128,0,0},{262144,262144,1280,128}};
int func_0019A5C8(void) { seed=seed*1664525u+1013904223u;return seed>>1; }
void func_00195108(void *p,int n) { memset(p,0,n); }
int SzEffect_GetFrom(void) { return 0; }
int SzEffect_GetTarget(void) { return 1; }
int SzEffect_GetModelPos2(int id,void *p) { (void)id;memset(p,0,16);return 0; }
int SzEffect_GetPos2(int w,int id,void *p) { (void)w;return SzEffect_GetModelPos2(id,p); }
int SzEffect_SetRefID2(int unit,int ref,int id) { (void)unit;(void)id;return ref; }
int SzEffect_GetRef2(int unit,int ref,void *p) { (void)ref;return SzEffect_GetModelPos2(unit,p); }

int SzEffect_GetModelRot2(int id,void *p) { (void)id;memset(p,0,12);return 0; }
float Ex3d_GetLookVector(void *p) { memset(p,0,16);return 0; }
void RhView_GetWorldScreenMatrix(void *p) { memcpy(p,camera,64); }
void RhGeom_GetScaleRotXYZTransMatrix(void *m,void *s,void *r,void *p) {
    (void)m;(void)s;(void)r;(void)p;
}
void RhGeom_MulMatrix(void *a,void *b) { (void)a;(void)b; }
float RhMath_SinI(int a) { return ((a&65535)-32768)/32768.f; }
uint8_t dotr_overlay_projection_work[512];
void *ExGetMyOT(void) { return NULL; }
int SzText_LoadRequest(int category,int id) { CHECK(category==5 || category==4);return id+1; }
static unsigned tex,blend,expected;
int ExAssignTexture(void *p,void *t,int mode) {
    (void)p;CHECK(mode==1);tex=(unsigned)t-1;
    if(tex==15) tex=2;
    return 0;
}
int ExAssignAlpha(void *p,int64_t a) { (void)p;blend=a&255;return 0; }
int func_001A23B0(float v) { return (int)v; }

static struct {
    uint16_t xy[8],uv[8];
    unsigned color[2],kind,key;
} reference[ORBIT_LIMIT];
static unsigned ring,band;
void SzEffect_SetBlackOutForBattle(int value) { (void)value; }
int Ex3d_RotTransPersAuto(float *src,void *work,void *m,uint8_t *p,float *depth) {
    (void)work;(void)m;
    *depth=128;
    ring=*p==8;
    band=*p==12;
    CHECK(ring || band || *p==9);
    uint16_t xy[8];
    for(unsigned j=0;j<4;++j) {
        float x=2048+src[4*j], y=2048+(src[4*j+1]+src[4*j+2]);
        if(!(x>=0 && x<=4095 && y>=0 && y<=4095)) return 0;
        xy[2*j]=(int)(16*x);xy[2*j+1]=(int)(16*y);
    }
    for(int j=0;j<4;++j) memcpy(p+(ring?24:32)+(band?24:16)*j,xy+2*j,4);
    return 1;
}
static int area(const uint16_t *p) {
    return (p[2]-p[0])*(p[5]-p[1])!=(p[3]-p[1])*(p[4]-p[0]);
}
void ExSortPrim(uint8_t *p,int ot,int z) {
    (void)ot;
    if(!p[19] && !(ring && p[51]) && !(band && p[67])) return;
    CHECK(expected<ORBIT_LIMIT);
    if(expected>=ORBIT_LIMIT) return;
    for(int j=0;j<4;++j) {
        memcpy(reference[expected].xy+2*j,p+(ring?24:32)+(band?24:16)*j,4);
        if(!ring) memcpy(reference[expected].uv+2*j,p+24+(band?24:16)*j,4);
    }
    uint16_t *xy=reference[expected].xy;
    if(!area(xy) && !area(xy+2)) return;
    reference[expected].kind=ring ? 7 : (tex*2+(blend==0x48));
    reference[expected].key=z;
    for(int j=0;j<2;++j) {
        uint8_t *c=p+16+(ring?32*j:band?48*j:0);
        reference[expected].color[j]=(gain(c[3])<<24)|(gain(c[0])<<16)|(gain(c[1])<<8)|gain(c[2]);
    }
    ++expected;
}

#define DECL(m) extern int baseline_##m(void *,int), dotr_play_##m(void *,int)
DECL(b425); DECL(b428); DECL(b520); DECL(b760); DECL(b547); DECL(b615);
DECL(b236); DECL(b396); DECL(b549); DECL(b606); DECL(b631);
typedef int (*play)(void *,int);
#define PAIR(m) {baseline_##m,dotr_play_##m}
static play pair[][2]={PAIR(b425),PAIR(b428),PAIR(b520),PAIR(b760),PAIR(b547),PAIR(b615),
                           PAIR(b236),PAIR(b396),PAIR(b549),PAIR(b606),PAIR(b631)};
static uint8_t scene[2][65536] __attribute__((aligned(32)));
static uint8_t storage[160*ORBIT_LIMIT] __attribute__((aligned(32)));
volatile unsigned active_case;
__attribute__((noinline)) int orbit_result(void) { return failures!=0; }

int main(void) {
    dotr_field_packet_buffer_t out={storage,sizeof(storage),0};
    orbit_quad_t *q=(void *)storage;
    for(unsigned i=0;i<128;++i) {
        pool.keys[i]=i%5 ? (i*317)%4095 : 112;
        q[i].v[0].oargb=pool.keys[i];
        q[i].v[1].oargb=i;
    }
    dotr_effect_order(pool.keys,128,pool.order);
    orbit_order(q,128);
    for(unsigned i=0;i<128;++i) CHECK(q[i].v[1].oargb==pool.order[i]);
    const unsigned ids[]={425,428,520,760,547,615,236,396,549,606,631};
    _Static_assert(sizeof(ids)/sizeof(*ids)==sizeof(pair)/sizeof(*pair), "missing orbit control");
    for(unsigned n=0;n<sizeof(ids)/sizeof(*ids);++n) {
        member=ids[n];
        unsigned selector=65536+member, mask=dotr_battle_pool_mask(selector);
        CHECK(orbit_slots(mask)!=NULL);
        CHECK(!orbit_slots(mask|DOTR_POOL_CELLS));
        for(unsigned j=0;j<n;++j)
            CHECK(!orbit_slots(mask|dotr_battle_pool_mask(65536+ids[j])));
        /* B606 needs only the shared particle sheet, smoke and gradient. */
        if(member!=606) CHECK(dotr_battle_orbit_begin(&out,0,0,selector)==-ESTALE);
        int rc;
        while((rc=prepare_orbit(1,orbit_slots(mask)))==-EAGAIN)
            CHECK(prepare_orbit(2,orbit_slots(mask))==-ESTALE);
        CHECK(!rc);
        if(n!=active_case) continue;
        unsigned start=quads;
        seed=45;
        memset(scene,0,sizeof(scene));
        for(unsigned tick=0;tick<600;++tick) {
            ++ticks;
            expected=0;
            out.bytes=0;
            unsigned saved=seed;
            int result=pair[n][0](scene[0],tick?-1:0);
            unsigned end=seed;
            seed=saved;
            CHECK(!dotr_battle_orbit_begin(&out,0,0,selector));
            CHECK(result==pair[n][1](scene[1],tick?-1:0));
            CHECK(seed==end);
            CHECK(!pool.error);
            CHECK(pool.count==expected);
            for(unsigned i=0;i<pool.count && i<expected && !failures;++i) {
                const pvr_vertex_t *v=(const void *)(storage+128*i);
                CHECK(v[0].oargb==reference[i].key);
                unsigned kind=v[1].oargb;
                CHECK(kind==reference[i].kind);
                for(unsigned j=0;j<4;++j) {
                    CHECK(v[j].argb==reference[i].color[j/2]);
                    CHECK(v[j].x*16==reference[i].xy[j*2] && v[j].y*16==reference[i].xy[j*2+1]);
                    CHECK(v[j].z==(v[0].oargb?1.f/128:1.f));
                    if(kind==7) continue;
                    int panel=member==236 && kind/2==2;
                    int model=member==396 && kind/2==2;
                    unsigned h=member==631 ? (kind/2 ? 32 : 128) :
                               panel || model || (member==425 && kind/2==1) ? 128 : 64;
                    unsigned w=panel ? 64 : model ? 32 : 128;
                    int inset=(member==547 || member==615) && kind/2==2;
                    CHECK(v[j].u*16*w+(inset || panel)*2048==(reference[i].uv[2*j]&16383));
                    CHECK(v[j].v*16*h+inset*1024==(reference[i].uv[2*j+1]&16383));
                }
            }
            CHECK(!dotr_battle_pool_finish(0));
            CHECK(out.bytes>=expected*128 && out.bytes<=expected*160);
            if(expected) {
                const pvr_vertex_t *last=(const void *)(storage+out.bytes-128);
                for(unsigned j=0;j<4;++j) CHECK(!last[j].oargb);
            }
            if(failures) return orbit_result();
            quads+=expected;
            if(expected>peak) peak=expected;
            if(result==8) break;
            CHECK(tick<599);
        }
        CHECK(quads>start);
    }
    CHECK(allocs==15 && reads==30);
    CHECK(ticks && quads);
    if(active_case<11) member=ids[active_case];
    CHECK(!dotr_battle_pool_close() && releases==15);
    return orbit_result();
}
