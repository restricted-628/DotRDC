/* Compare all ticks of the selected entries against the previous SH-4
 * objects, using a controlled camera and the real selected packet writer. */
#include "../graphics/ready_texture_read.h"
static unsigned reads, allocs;
volatile unsigned cases, failures, ticks, quads, peak, bad_tick, bad_line;
#define CHECK(x) do { ++cases; if(!(x)) { if(!failures) {bad_tick=ticks;bad_line=__LINE__;} ++failures; } } while(0)
static uint8_t textures[3][32768] __attribute__((aligned(32)));
static int cold(dotr_vram_read_t *r,const char *path,size_t n,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t off) {
    (void)r;
    unsigned i=reads/2;
    CHECK(i<3 && s->vram==textures[i] && !off && !e->offset);
    CHECK(n==(8192u<<i) && e->stored_bytes==n && e->logical_bytes==n);
    CHECK(!strcmp(path,i==0?"/cd/UI/BATRISE.PVR":i==1?"/cd/UI/BATPOOL.PVR":"/cd/UI/BATRING.PVR"));
    return ++reads&1 ? -EAGAIN : 0;
}
#define dotr_ready_texture_step cold
#include "../graphics/battle_pool.c"
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    (void)list;
    memset(c,0,sizeof(*c));
}

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    CHECK(allocs<3 && w==(64u<<allocs) && h==64 && layout==PVR_TXR_SURFACE_TWIDDLED && !mip);
    CHECK(fmt==(allocs==1?PVR_TXR_SURFACE_ARGB4444:PVR_TXR_SURFACE_ARGB1555));
    s->vram=textures[allocs++];
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    return s->vram==textures[1]?PVR_TXRFMT_ARGB4444:PVR_TXRFMT_ARGB1555;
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
    if(side!=128) {
        unsigned k=h-emitter_headers;
        CHECK(c->txr.uv_clamp==PVR_UVCLAMP_UV && c->depth.write==PVR_DEPTHWRITE_DISABLE);
        CHECK(c->blend.dst==(k>=13?PVR_BLEND_INVSRCALPHA:PVR_BLEND_ONE));
        static const unsigned blocks[]={0,2,4,6,1,3,5,7};
        if(k>=5) CHECK(side==32 && address==textures[1]+2048*blocks[(k-5)%8]);
        else CHECK(side==64 && address==(k?textures[2]+8192*(k-1):textures[0]));
    }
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
int LkInitTexBtl(int *out,int id) { *out=id;return 0; }
void *ExGetMyOT(void) { return NULL; }
static unsigned alpha_mode, texture_id, expected, member;
volatile unsigned actual_kind, original_kind, actual_key, original_key;
static struct { uint32_t color; unsigned kind,key; uint16_t xy[8]; } reference[160];
int ExAssignTexture(void *p,void *t,int mode) {
    (void)p;CHECK(mode==1);texture_id=(unsigned)t;return 0;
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
void ExSortPrim(uint8_t *p,int ot,int z) {
    (void)ot;
    if(!p[19]) return;
    CHECK(expected<160);
    if(expected>=160) return;
    unsigned stride=*p==12?24:16;
    unsigned u=*(uint16_t *)(p+24)&16383, v=*(uint16_t *)(p+26)&16383;
    reference[expected].kind=member==197?0:texture_id?1+u/1024:
        (alpha_mode==0x44?13:5)+u/512+4*(v/512);
    reference[expected].key=z;
    reference[expected].color=(gain(p[19])<<24)|(gain(p[16])<<16)|(gain(p[17])<<8)|gain(p[18]);
    for(int j=0;j<4;++j) memcpy(reference[expected].xy+j*2,p+32+j*stride,4);
    ++expected;
}

#define DECL(m) extern int baseline_##m(void *,int), dotr_play_##m(void *,int)
DECL(b197); DECL(b227); DECL(b514);
typedef int (*play)(void *,int);
static play pair[][2]={{baseline_b197,dotr_play_b197},{baseline_b227,dotr_play_b227},
                       {baseline_b514,dotr_play_b514}};
static uint32_t scene[0x1600/4], backup[2][0x1600/4];
static uint8_t storage[32768] __attribute__((aligned(32)));
__attribute__((noinline)) int emitter_result(void) { return failures!=0; }
int main(void) {
    dotr_field_packet_buffer_t out={storage,sizeof(storage),0};
    const unsigned ids[]={197,227,514}, duration[]={170,256,310};
    for(unsigned n=0;n<3;++n) {
        member=ids[n];
        unsigned selector=65536+member, mask=dotr_battle_pool_mask(selector);
        unsigned rng=1;
        memset(backup,0,sizeof(backup));
        for(int j=0;j<(n==0?1:n==1?2:0);++j) {
            CHECK(dotr_battle_pool_service(1,mask)==-EAGAIN);
            CHECK(dotr_battle_emitter_begin(&out,0,0,selector)==-ESTALE);
            CHECK(dotr_battle_pool_service(2,mask)==-ESTALE);
        }
        CHECK(!dotr_battle_pool_service(1,mask));
        CHECK(!dotr_battle_pool_service(1,mask));
        for(unsigned t=0;t<=duration[n];++t) {
            ++ticks;
            seed=rng;expected=0;
            memcpy(scene,backup[0],sizeof(scene));
            int old=pair[n][0](scene,t?-1:0);
            memcpy(backup[0],scene,sizeof(scene));
            unsigned consumed=seed;
            seed=rng;out.bytes=0;
            CHECK(!dotr_battle_emitter_begin(&out,0,0,selector));
            memcpy(scene,backup[1],sizeof(scene));
            int now=pair[n][1](scene,t?-1:0);
            memcpy(backup[1],scene,sizeof(scene));
            CHECK(!pool.error && now==old && seed==consumed && (now==8)==(t==duration[n]));
            rng=seed;
            /* Legacy slot 1 stored a texture handle in the ring. */
            if(n) {
                CHECK(backup[0][0xe0/4]==1 && !backup[1][0xe0/4]);
                CHECK(!memcmp(backup[0],backup[1],0xe0));
                CHECK(!memcmp(backup[0]+0xe4/4,backup[1]+0xe4/4,sizeof(scene)-0xe4));
            } else CHECK(!memcmp(backup[0],backup[1],sizeof(scene)));
            CHECK(pool.count==expected);
            if(expected>peak) peak=expected;
            quads+=pool.count;
            for(unsigned i=0;i<pool.count && i<expected;++i) {
                if(!failures && (pool.kinds[i]!=reference[i].kind || pool.keys[i]!=reference[i].key)) {
                    actual_kind=pool.kinds[i];original_kind=reference[i].kind;
                    actual_key=pool.keys[i];original_key=reference[i].key;
                }
                CHECK(pool.kinds[i]==reference[i].kind && pool.keys[i]==reference[i].key);
                pvr_vertex_t *v=(pvr_vertex_t *)storage+i*4;
                for(int k=0;k<4;++k) {
                    CHECK(v[k].argb==reference[i].color && v[k].u==(k&1) && v[k].v==k/2);
                    CHECK(v[k].x*16==reference[i].xy[2*k] && v[k].y*16==reference[i].xy[2*k+1]);
                    CHECK(v[k].z==(pool.keys[i]?1.f/128:1.f));
                }
            }
            CHECK(!dotr_battle_pool_finish(0) && out.bytes>=expected*128);
            if(failures) return emitter_result();
        }
    }
    CHECK(allocs==3 && reads==6 && peak>100);
    return emitter_result();
}
