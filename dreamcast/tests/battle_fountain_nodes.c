/* Compare all ticks of the selected entries against the previous SH-4
 * objects, using a controlled camera and the real selected packet writer. */
#include "../graphics/ready_texture_read.h"
static unsigned reads, allocs;
volatile unsigned cases, failures, ticks, quads, peak, bad_tick, bad_line;
#define CHECK(x) do { ++cases; if(!(x)) { if(!failures) {bad_tick=ticks;bad_line=__LINE__;} ++failures; } } while(0)
volatile unsigned member, active_case;
static unsigned releases;
static uint8_t textures[3][32768] __attribute__((aligned(32)));
static int cold(dotr_vram_read_t *r,const char *path,size_t n,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t off) {
    (void)r;
    unsigned i=reads/2;
    if(active_case>=10) {
        unsigned variant=member==103 ? 0 : member==274 ? 1 : 2;
        CHECK(i<(variant==2 ? 2 : 3) && !off && s->vram==textures[i]);
        CHECK(!strcmp(path,"/cd/UI/BATSHOW.PVR") && n==131072);
        CHECK(e->offset==(i==0 ? 16384*variant : i==1 ? (variant ? 81920u : 49152u) : 114688+8192*variant));
        CHECK(e->logical_bytes==e->stored_bytes && e->stored_bytes==(i==0 ? 16384 : i==1 ? 32768 : 8192));
        return ++reads&1 ? -EAGAIN : 0;
    }
    if(active_case>=7) {
        const unsigned off102[]={32768,65536,81920}, bytes[]={32768,16384,4096};
        bool drift=i && member!=102;
        CHECK(i<3 && s->vram==textures[i] && !off && e->stored_bytes==e->logical_bytes);
        CHECK(e->offset==(drift || member==47 ? 0 : off102[i]));
        CHECK(e->stored_bytes==(drift ? 2048 : bytes[i]));
        CHECK(n==(drift ? 22528 : 86016));
        CHECK(!strcmp(path,drift ? "/cd/UI/BATDRIFT.PVR" : "/cd/UI/BATBEAM.PVR"));
        return ++reads&1 ? -EAGAIN : 0;
    }
    if(member==545) {
        CHECK(!i && s->vram==textures[0] && !off && !e->offset);
        CHECK(!strcmp(path,"/cd/UI/BATLINE.PVR") && n==32768);
        CHECK(e->stored_bytes==16384 && e->logical_bytes==16384);
        return ++reads&1 ? -EAGAIN : 0;
    }
    if(member==57 || member==416) {
        int shared=member==416 && !i;
        CHECK(i<2 && s->vram==textures[i] && !off);
        CHECK(!strcmp(path, shared ? "/cd/UI/BATPOOL.PVR" : "/cd/UI/BATDRIFT.PVR"));
        CHECK(n==(shared ? 16384 : 22528));
        CHECK(e->offset==(member==57 ? 2048*i : 6144*i));
        CHECK(e->logical_bytes==e->stored_bytes && e->stored_bytes==(member==57 ? 2048u<<i : 16384u));
        return ++reads&1 ? -EAGAIN : 0;
    }
    int shared=(member==447 || member==416) && !i;
    const char *paths[]={"/cd/UI/BATBLM1.PVR","/cd/UI/BATLINE.PVR","/cd/UI/BATORBIT.PVR","/cd/UI/BATLINE.PVR"};
    const size_t offsets[]={0,0,98304,16384}, sizes[]={16384,32768,131072,32768};
    CHECK(i<2 && s->vram==textures[i] && !off && e->offset==offsets[active_case]);
    CHECK(n==(shared?16384:sizes[active_case]) && e->stored_bytes==16384 && e->logical_bytes==16384);
    CHECK(!strcmp(path,shared?"/cd/UI/BATPOOL.PVR":paths[active_case]));
    return ++reads&1 ? -EAGAIN : 0;
}
#define dotr_ready_texture_step cold
#include "../graphics/battle_pool.c"
void dotr_vram_read_cancel(dotr_vram_read_t *r) { (void)r;CHECK(0); }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t v) {
    (void)r;(void)v;CHECK(0);return -EINVAL;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) { CHECK(s->vram); ++releases; }
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    (void)list;
    memset(c,0,sizeof(*c));
}

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    if(active_case>=10) {
        CHECK(allocs<3 && w==(allocs==2 ? 64 : 128) && h==(allocs==1 ? 128 : 64));
        CHECK(fmt==(allocs==1 ? PVR_TXR_SURFACE_ARGB4444 : PVR_TXR_SURFACE_ARGB1555));
    } else if(active_case>=7) {
        CHECK(allocs<3 && w==(allocs ? 32 : 128));
        CHECK(h==(!allocs ? 128 : member!=102 ? 32 : allocs==1 ? 256 : 64));
        CHECK(fmt==(member==102 && allocs ? PVR_TXR_SURFACE_ARGB4444 : PVR_TXR_SURFACE_ARGB1555));
    } else {
        CHECK(allocs<2 && w==(member==57 ? 32u>>allocs : 128) && h==(member==57 ? 32u<<(2*allocs) : 64) && layout==PVR_TXR_SURFACE_TWIDDLED && !mip);
        CHECK(fmt==((member==447 || member==416) && !allocs?PVR_TXR_SURFACE_ARGB4444:PVR_TXR_SURFACE_ARGB1555));
    }
    s->vram=textures[allocs++];
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    if(active_case>=10 && s->vram==textures[1]) return PVR_TXRFMT_ARGB4444;
    if(member==102 && s->vram!=textures[0]) return PVR_TXRFMT_ARGB4444;
    return (member==447 || member==416) && s->vram==textures[0]?PVR_TXRFMT_ARGB4444:PVR_TXRFMT_ARGB1555;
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
    if(active_case>=10) {
        CHECK(c->blend.src==PVR_BLEND_SRCALPHA && c->blend.dst==PVR_BLEND_ONE);
        if(h!=&fountain.disc) {
            unsigned k=h-fountain.cells;
            CHECK(k<=12 && side==(k<8 ? 32 : 64) && c->txr.uv_clamp==PVR_UVCLAMP_UV);
            CHECK(address==(k<8 ? textures[0]+2048*(2*(k%4)+k/4) :
                k<12 ? textures[1]+8192*(2*(k%2)+(k-8)/2) : textures[2]));
        }
    } else if(active_case>=7) {
        unsigned k=h-fountain.cells;
        CHECK(c->txr.uv_clamp==(k==8 ? PVR_UVCLAMP_NONE : PVR_UVCLAMP_UV));
        CHECK(k==8 ? address==textures[0] : k<5 && address==textures[1+k/4]+4096*(k%4));
    } else if(member==416 && h==&fountain.disc) {
        CHECK(c->blend.src==PVR_BLEND_INVDESTCOLOR && c->blend.dst==PVR_BLEND_ZERO);
        CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE && c->depth.comparison==PVR_DEPTHCMP_GEQUAL);
    } else if(member==57) {
        unsigned k=h-fountain.cells;
        CHECK(k<9 && side==(k ? 16 : 32) && address==(k ? textures[1]+512*(k-1) : textures[0]));
    } else if(side==32 && h!=&fountain.disc) {
        unsigned k=h-fountain.cells;
        CHECK(c->txr.uv_clamp==PVR_UVCLAMP_UV && c->depth.write==PVR_DEPTHWRITE_DISABLE);
        CHECK(c->blend.src==PVR_BLEND_SRCALPHA && c->blend.dst==PVR_BLEND_ONE);
        uint8_t *base=textures[(member==447 || member==416) && k<8];
        CHECK(k<16 && address==base+2048*((k%4)*2+k%8/4));
    }
    memset(h,0x80,sizeof(*h));
    if(member==416 && side==32)
        ((uint8_t *)h)[28]=h==&fountain.disc ? 16 : (unsigned)(h-fountain.cells);
}
static unsigned filter,black;
void SzEffect_SetBlackOutForBattle(int v) { black=v; }
void SzEffect_SetModelFilter2(int id,int v) { filter=filter*31+id+v; }
int LkRotSF(void *p) { extern void LkSetCoordinate(void *);LkSetCoordinate(p);return 0; }
float func_001A6970(float v) { return __builtin_fabsf(v); }
float func_001A6C60(float v) { return __builtin_sqrtf(v); }
void RhGeom_NormalizeVector(float *v) {
    float n=func_001A6C60(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if(n>0) for(int j=0;j<3;++j) v[j]/=n;
}
float RhMath_Sin(float a) { return __builtin_sinf(a); }
float RhMath_Cos(float a) { return __builtin_cosf(a); }
#include "../../src/render/effect_billboard.inc"
int func_001A22C0(float v) { return (int)v; }
unsigned func_001A23B0(float v) { return (unsigned)v; }
int LkInitTex2(int *out,int id) { (void)id;*out=0;return 0; }
static unsigned seed;
static float origin[4];
float D_01E03500_b103[16], D_01E03680_b244[16], D_01E03980_b274[16], D_01E03800_b419[16];
void Ex3d_GetLookMatrix(void *m) {
    memset(m,0,64);
    for(int j=0;j<4;++j) ((float *)m)[j*5]=1;
}
static float camera[4][4]={{128,0,0,0},{0,128,0,0},{0,128,0,0},{262144,262144,1280,128}};
int func_0019A5C8(void) { seed=seed*1664525u+1013904223u;return seed>>1; }
void func_00195108(void *p,int n) { memset(p,0,n); }
int SzEffect_GetFrom(void) { return 0; }
int SzEffect_GetTarget(void) { return 1; }
int SzEffect_GetModelPos2(int id,void *p) { (void)id;memset(p,0,16);return 0; }
int SzEffect_GetPos2(int w,int id,void *p) { (void)w;return SzEffect_GetModelPos2(id,p); }
int SzEffect_SetRefID2(int unit,int ref,int id) { (void)unit;(void)id;return ref; }
int SzEffect_GetRef2(int unit,int ref,void *p) { (void)ref;return SzEffect_GetModelPos2(unit,p); }
int SzEffect_ReqMotionBlur2(int a,int b,int c,int d,int e,int f) {
    (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;
}
float *SzView_GetSP(int i) { (void)i;return origin; }
float SzView_GetScreenDistance(int i) { (void)i;return 800; }
void LkInitCoordinate(void *p) { memset(p,0,112); }
void LkSetCoordinate(void *p) { memcpy((uint8_t *)p+48,camera,64); }
int LkChangeAxisY(void *a,void *b,void *c) { (void)a;(void)b;(void)c;return 0; }
int LkDecrBYTE(uint8_t *p,int target,int step) { *p=*p>=target+step?*p-step:target;return 0; }
int LkIncrBYTE(uint8_t *p,int target,int step) { *p=*p<=target-step?*p+step:target;return 0; }
int LkGetRandVec(float *v,float len) {
    for(unsigned j=0;j<3;++j) v[j]=len*(func_0019A5C8()%7);
    return 0;
}
float RhMath_SinI(int a) { return ((a&65535)-32768)/32768.f; }
float RhMath_CosI(int a) { return RhMath_SinI(a+16384); }

/* Baseline packet sink: the only rotations supplied to this helper must
 * be identity. Preserve the controller's independent TR tick and RNG. */
uint8_t dotr_overlay_projection_work[512];
int LkCheckFlag(unsigned f,int bit) { return !!(f&(1u<<bit)); }
int LkInitTexBtl(int *out,int id) { (void)id;*out=0;return 0; }
void *ExGetMyOT(void) { return NULL; }
static unsigned alpha_mode, expected, discs, history, history_ticks;
int ExAssignFrameBuffer(void *p,int mode) {
    CHECK(active_case>=6 && mode==1 && *(uint8_t *)p==5);
    return 0;
}
static struct { uint32_t color; unsigned kind,key,height,second; uint16_t xy[8]; } reference[2080], fan[36];
int ExAssignTexture(void *p,void *t,int mode) {
    (void)p;CHECK(mode==1);(void)t;return 0;
}
int ExAssignAlpha(void *p,int64_t a) { (void)p;alpha_mode=a&255;return 0; }
int ExAssignClamp(void *p,int64_t c) { (void)p;(void)c;return 0; }
void RhGeom_GetRotXYZMatrix(void *m,int *a) { (void)m;CHECK(!(a[0]|a[1]|a[2])); }
void RhGeom_MulMatrixVector(void *out,void *m,void *v) { (void)m;memcpy(out,v,12); }
void LkAddVector(float *dst,float *v) { for(int i=0;i<3;++i) dst[i]+=v[i]; }
float ShFx_GetDrawSize(float s,float w) { return s/(w/256.f); }
int ShFx_isClip(uint16_t *p) { return p[0]>=22528 && p[0]<=43008 && p[1]>=25600 && p[1]<=39936; }
int Ex3d_RotTransPers(float *p,void *m,uint16_t *out,float *z) {
    (void)m;
    *z=128;
    float x=2048+p[0], y=2048+(p[1]+p[2]);
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095)) return 0;
    out[0]=(int)(16*x);out[1]=(int)(16*y);return 1;
}
int Ex3d_RotTransPersAutoCalcQ(float *src,void *work,void *m,uint8_t *p,float *depth) {
    (void)work;
    for(int j=0;j<4;++j)
        if(!Ex3d_RotTransPers(src+j*4,m,(uint16_t *)(p+32+j*24),depth)) return 0;
    return 1;
}

static int area(const uint16_t *p) {
    return sh4der_tri_area_px_ok(p[0],p[1],p[2],p[3],p[4],p[5],1.f);
}
/* Only the per-corner gradient and scroll vary. Keep the oracle
 * compact so the simulator stack stays above the fake VRAM. */
static struct { uint32_t argb; float u,v; } beams[2080][4];
void ExSortPrim(uint8_t *p,int ot,int z) {
    (void)ot;
    if(active_case>=10 && ((*p==5 && alpha_mode==0x48) || *p==6)) {
        CHECK(alpha_mode==0x48 && expected<2080);
        if(!p[19] || expected>=2080) return;
        uint16_t *xy=reference[expected].xy;
        for(int j=0;j<4;++j) memcpy(xy+2*j,p+24+(*p==5 ? j*8 : (j==3 ? 2 : j)*16),4);
        if(!area(xy) && !area(xy+2)) return;
        reference[expected].kind=13;
        reference[expected].key=z;
        reference[expected].height=reference[expected].second=0;
        reference[expected].color=(gain(p[19])<<24)|(gain(p[16])<<16)|(gain(p[17])<<8)|gain(p[18]);
        CHECK(z==(*p==6 ? 128 : 0));
        ++expected;
        return;
    }
    if(*p==5) {
        CHECK(active_case>=6 && !expected && !discs && !history && !z);
        CHECK(alpha_mode==0x44 && p[19]==96);
        CHECK(*(uint32_t *)(p+32)==0x71f86bf8 && *(uint32_t *)(p+48)==0x8df893f8);
        CHECK(*(float *)(p+40)==0.625f && *(float *)(p+44)==0.875f);
        history=1;
        ++history_ticks;
        return;
    }
    CHECK(*p==6 || *p==9 || *p==12);
    if(active_case>=7 && active_case<10 && *p==12) {
        CHECK(alpha_mode==0x48 && expected<2080);
        if(!p[19] && !p[43]) return;
        if(expected>=2080) return;
        uint16_t *xy=reference[expected].xy;
        for(int j=0;j<4;++j) memcpy(xy+2*j,p+32+24*j,4);
        if(!area(xy) && !area(xy+2)) return;
        reference[expected].kind=8;
        reference[expected].key=z;
        for(int j=0;j<4;++j) {
            uint8_t *v=p+16+j*24;
            beams[expected][j].argb=(gain(v[3])<<24)|(gain(v[0])<<16)|(gain(v[1])<<8)|gain(v[2]);
            beams[expected][j].u=(*(uint16_t *)(v+8)&0x3fff)/2048.f;
            beams[expected][j].v=(*(uint16_t *)(v+10)&0x3fff)/2048.f;
        }
        ++expected;
        return;
    }
    if(!p[19]) return;
    CHECK(alpha_mode==(member==416 && z ? 0x42 : 0x48));
    uint32_t color=(gain(p[19])<<24)|(gain(p[16])<<16)|(gain(p[17])<<8)|gain(p[18]);
    if(*p==6) {
        CHECK(!z && discs<36);
        if(discs>=36) return;
        for(int j=0;j<3;++j) memcpy(fan[discs].xy+j*2,p+24+j*16,4);
        fan[discs].color=color;
        if(area(fan[discs].xy)) ++discs;
        return;
    }
    CHECK(expected<2080);
    if(expected>=2080) return;
    unsigned u=*(uint16_t *)(p+24)&16383, v=*(uint16_t *)(p+26)&16383;
    int line=*p==9 && u==(*(uint16_t *)(p+40)&16383);
    reference[expected].kind=u/512+4*(v/512)+((member==447 || member==416) && !line ? 8 : 0);
    if(member==57) reference[expected].kind=line ? 0 : 1+v/256;
    if(member==416) reference[expected].kind=u/512+4*(v/512)+(z ? 8 : 0);
    if(member==47 || member==600) reference[expected].kind=0;
    if(active_case>=10 && !line) {
        reference[expected].kind=*p==12 ? 8+u/1024+2*(v/1024) : 12;
        if(*p==9) CHECK(z==128); /* all four W are 128 in this camera */
    }
    if(member==102) reference[expected].kind=u/512+4*(v/1024);
    reference[expected].height=line ? (member==496 ? 16 : member==102 ? 64 : 32) : 0;
    reference[expected].second=line && member==496 && v%512;
    reference[expected].key=z;
    reference[expected].color=color;
    uint16_t *xy=reference[expected].xy;
    for(int j=0;j<4;++j) memcpy(xy+j*2,p+32+j*(*p==12 ? 24 : 16),4);
    if(area(xy) || area(xy+2)) ++expected;
}

#define DECL(m) extern int baseline_##m(void *,int), dotr_play_##m(void *,int)
DECL(b269); DECL(b447); DECL(b489); DECL(b496); DECL(b057); DECL(b416); DECL(b545); DECL(b047); DECL(b102); DECL(b600);
DECL(b103); DECL(b244); DECL(b274); DECL(b419);
typedef int (*play)(void *,int);
static play pair[][2]={{baseline_b269,dotr_play_b269},{baseline_b447,dotr_play_b447},
                       {baseline_b489,dotr_play_b489},{baseline_b496,dotr_play_b496},
                       {baseline_b057,dotr_play_b057},{baseline_b416,dotr_play_b416},
                       {baseline_b545,dotr_play_b545},
                       {baseline_b047,dotr_play_b047},{baseline_b102,dotr_play_b102},
                       {baseline_b600,dotr_play_b600},
                       {baseline_b103,dotr_play_b103},{baseline_b244,dotr_play_b244},
                       {baseline_b274,dotr_play_b274},{baseline_b419,dotr_play_b419}};
static uint32_t scene[0x4800/4], backup[2][0x4800/4];
static uint8_t storage[336*1024] __attribute__((aligned(32)));
static unsigned subtracts;
static void check_hit(size_t bytes) {
    /* Both source populations have constant depth in this camera. The
     * second draw sorts first, and ties are last-in first-out. */
    unsigned cursor=0;
    for(unsigned i=expected;i--;) {
        unsigned passes=reference[i].kind>=8 ? 3 : 1;
        if(passes==3) ++subtracts;
        for(unsigned j=0;j<passes;++j) {
            int invert=j!=passes/2;
            CHECK(cursor+160<=bytes);
            if(cursor+160>bytes) return;
            CHECK(storage[cursor+28]==(invert ? 16 : reference[i].kind));
            pvr_vertex_t *v=(void *)(storage+cursor+32);
            for(int k=0;k<4;++k) {
                CHECK(v[k].argb==(invert ? UINT32_MAX : reference[i].color));
                CHECK(v[k].x*16==reference[i].xy[2*k] && v[k].y*16==reference[i].xy[2*k+1]);
                CHECK(!v[k].oargb && v[k].z==(reference[i].key ? 1.f/128 : 1.f));
            }
            cursor+=160;
        }
    }
    CHECK(cursor==bytes);
}
__attribute__((noinline)) int fountain_result(void) { return failures!=0; }
int main(void) {
    dotr_field_packet_buffer_t out={storage,sizeof(storage),0};
    const unsigned ids[]={269,447,489,496,57,416,545,47,102,600,103,244,274,419};
    unsigned n=active_case;
    member=ids[n];
    unsigned selector=65536+member, mask=dotr_battle_pool_mask(selector), rng=1;
    for(unsigned j=0;j<(member==102 || member==103 || member==274 ? 3 : n==1 || n==4 || n==5 || n>=7 ? 2 : 1);++j) {
        CHECK(dotr_battle_pool_service(1,mask)==-EAGAIN);
        CHECK(dotr_battle_fountain_begin(&out,0,0,selector)==-ESTALE);
        CHECK(dotr_battle_pool_service(2,mask)==-ESTALE);
    }
    CHECK(!dotr_battle_pool_service(1,mask));
    CHECK(!dotr_battle_pool_service(1,mask));
    for(unsigned t=0;t<500;++t) {
        ++ticks;
        seed=rng;expected=discs=filter=black=history=0;
        memcpy(scene,backup[0],sizeof(scene));
        int old=pair[n][0](scene,t?-1:0);
        memcpy(backup[0],scene,sizeof(scene));
        unsigned consumed=seed, model=filter, fade=black;
        seed=rng;out.bytes=filter=black=0;
        CHECK(!dotr_battle_fountain_begin(&out,0,0,selector));
        memcpy(scene,backup[1],sizeof(scene));
        int now=pair[n][1](scene,t?-1:0);
        memcpy(backup[1],scene,sizeof(scene));
        CHECK(!pool.error && now==old && seed==consumed);
        CHECK(black==fade && filter==model);
        rng=seed;
        CHECK(!memcmp(backup[0],backup[1],sizeof(scene)));
        CHECK(pool.count==expected);
        if(expected>peak) peak=expected;
        quads+=pool.count;
        for(unsigned i=0;i<pool.count && i<expected;++i) {
            pvr_vertex_t *v=(pvr_vertex_t *)storage+i*4;
            CHECK(v[0].oargb==reference[i].key && v[1].oargb==reference[i].kind);
            unsigned h=reference[i].height;
            float start=reference[i].second ? 16.5f/32 : 0;
            for(int k=0;k<4;++k) {
                float u=h ? (k>>1)*(31.f/32) : (float)(k&1);
                float y=h ? ((k&1) ? (start ? 31.f : h-1)/32.f : start) : (float)(k>>1);
                if(!h && (member==57 || member==416)) {
                    float edge=member==57 ? 15.f/16 : 31.f/32;
                    u*=edge; y*=edge;
                }
                if(n>=7 && n<10 && reference[i].kind==8) {
                    CHECK(v[k].argb==beams[i][k].argb);
                    CHECK(v[k].u==beams[i][k].u && v[k].v==beams[i][k].v);
                } else {
                    if(h==64) y/=2;
                    if(n>=10 && reference[i].kind==12) {
                        float edge=member==103 || member==274 ? 63.f/64 : 31.f/32;
                        u*=edge; y*=edge;
                    }
                    uint32_t color=reference[i].color;
                    if(n>=10 && reference[i].kind==13 && reference[i].key && k) color&=0xffffff;
                    CHECK(v[k].argb==color && v[k].u==u && v[k].v==y);
                }
                CHECK(v[k].x*16==reference[i].xy[2*k] && v[k].y*16==reference[i].xy[2*k+1]);
                CHECK(v[k].z==(reference[i].key ? 1.f/128 : 1.f));
            }
        }
        CHECK(!dotr_battle_pool_finish(0) && out.bytes>=expected*128+discs*96);
        CHECK(dotr_battle_pool_has_history()==!!history);
        if(member==416) check_hit(out.bytes);
        if(failures) return fountain_result();
        for(unsigned i=0;i<discs;++i) {
            pvr_vertex_t *v=(void *)(storage+out.bytes-96*(i+1));
            for(int j=0;j<3;++j) {
                CHECK(v[j].argb==(j ? fan[i].color&0xffffff : fan[i].color));
                CHECK(v[j].x*16==fan[i].xy[2*j] && v[j].y*16==fan[i].xy[2*j+1]);
                CHECK(v[j].z==1);
            }
        }
        if(failures || now==8) break;
    }
    CHECK(ticks<500 && peak>0 && reads==2*allocs);
    if(member==416) {
        CHECK(subtracts && ticks==171);
        out.bytes=32;out.capacity=32+480-32;
        CHECK(!dotr_battle_fountain_begin(&out,0,0,selector));
        pvr_vertex_t *v=(void *)(storage+32);
        memset(v,0,128);
        v[1].oargb=8;
        pool.count=1;
        CHECK(dotr_battle_pool_finish(0)==-ENOSPC && out.bytes==32);
    }
    if(n>=6) CHECK(history_ticks && history_ticks<ticks);
    if(member==57) CHECK(ticks==126);
    CHECK(!dotr_battle_pool_close() && releases==allocs);
    return fountain_result();
}
