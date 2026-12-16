/* Compare all ticks of the selected entries against the previous SH-4
 * objects, using a controlled camera and the real selected packet writer. */
#include "../graphics/ready_texture_read.h"
static unsigned reads, allocs;
volatile unsigned cases, failures, ticks, quads, peak, bad_tick, bad_line;
#define CHECK(x) do { ++cases; if(!(x)) { if(!failures) {bad_tick=ticks;bad_line=__LINE__;} ++failures; } } while(0)
volatile unsigned member, active_case;
static unsigned releases;
volatile unsigned peak_bytes;
static uint8_t textures[6][32] __attribute__((aligned(32)));
static int cold(dotr_vram_read_t *r,const char *path,size_t n,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t off) {
    (void)r;
    unsigned i=reads/2;
    CHECK(path && n>=e->offset+e->logical_bytes && e->stored_bytes==e->logical_bytes);
    CHECK(off==0 || (off==32768 && e->offset==131072));
    CHECK(i<7 && s->vram==textures[i-!!off]);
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

    (void)fmt;
    CHECK(allocs<6 && w<=256 && h<=128 && layout==PVR_TXR_SURFACE_TWIDDLED && !mip);
    s->vram=textures[allocs++];
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    (void)s;return PVR_TXRFMT_ARGB1555;
}
#define CONTEXT(kind) \
void pvr_##kind##_cxt_txr(pvr_##kind##_cxt_t *c,pvr_list_t l,int f,int w,int h, \
                          pvr_ptr_t a,pvr_filter_mode_t filter) { \
    (void)f;(void)h;CHECK(l==PVR_LIST_TR_POLY && filter==PVR_FILTER_BILINEAR); \
    (void)a;(void)w;memset(c,0,sizeof(*c)); \
}
CONTEXT(sprite)
CONTEXT(poly)
void pvr_sprite_compile(pvr_sprite_hdr_t *h,const pvr_sprite_cxt_t *c) {
    (void)c;memset(h,0x80,sizeof(*h));
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(h,0x80,sizeof(*h));
}
static unsigned filter,black,alpha_mode,expected;
void SzEffect_SetBlackOutForBattle(int v) { black=v; }
void SzEffect_SetModelFilter2(int id,int v) { filter=filter*31+id+v; }
float func_001A6970(float v) { return __builtin_fabsf(v); }
float func_001A6C60(float v) { return __builtin_sqrtf(v); }
void RhGeom_NormalizeVector(float *v) {
    float n=func_001A6C60(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if(n>0) for(int j=0;j<3;++j) v[j]/=n;
}
float RhMath_Sin(float a) { return __builtin_sinf(a); }
float RhMath_Cos(float a) { return __builtin_cosf(a); }
unsigned func_001A23B0(float v) { return (unsigned)v; }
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
int SzEffect_GetRef2(int unit,int ref,void *p) { float pos[]={ref*3.f,unit*2.f+ref,ref*0.25f,1};
    memcpy(p,pos,sizeof pos);return 0; }
int SzEffect_ReqMotionBlur2(int a,int b,int c,int d,int e,int f) {
    (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;
}
float *SzView_GetSP(int i) { (void)i;return origin; }
float SzView_GetScreenDistance(int i) { (void)i;return 800; }
int LkCheckFlag(unsigned f,int bit) { return !!(f&(1u<<bit)); }
int LkInitTexBtl(int *out,int id) { (void)id;*out=0;return 0; }
void *ExGetMyOT(void) { return NULL; }
int ExAssignTexture(void *p,void *t,int mode) {
    (void)p;CHECK(mode==1);(void)t;return 0;
}
int ExAssignAlpha(void *p,int64_t a) { (void)p;alpha_mode=a&255;return 0; }
int ExAssignClamp(void *p,int64_t c) { (void)p;(void)c;return 0; }
int Ex3d_RotTransPers(float *p,void *m,uint16_t *out,float *z) {
    (void)m;
    if(z) *z=128;
    float x=2048+p[0], y=2048+(p[1]+p[2]);
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095)) return 0;
    out[0]=(int)(16*x);out[1]=(int)(16*y);return 1;
}
static int area(const uint16_t *p) {
    return sh4der_tri_area_px_ok(p[0],p[1],p[2],p[3],p[4],p[5],1.f);
}

float func_001A6898(float v) { return RhMath_Cos(v); }
float func_001A6A88(float v) { return RhMath_Sin(v); }
float func_001A6C18(float a,float b) { return atan2f(a,b); }
int func_001A22C0(float v) { return (int)v; }
int SzEffect_GetModelRot2(int unit,void *p) { return SzEffect_GetModelPos2(unit,p); }
void SzEffect_SetPointLightForMonster(int value) { filter=filter*31+value; }
int SzText_LoadRequest(int category,int id) { return category*100+id; }
void RhView_GetWorldScreenMatrix(void *m) { memcpy(m,camera,64); }
void RhGeom_GetScaleRotXYZTransMatrix(void *m,void *s,void *r,void *t) {
    (void)m;(void)s;(void)r;(void)t;
}
void RhGeom_MulMatrix(void *m,void *l) { (void)m;(void)l; }
float RhGeom_GetVectorScalor(const void *v) {
    const float *p=v;
    return sqrtf(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
}

static struct { uint16_t xy[8]; unsigned color[4],key,flat; uint16_t uv[8]; } reference[4096];
void ExSortPrim(uint8_t *p,int ot,int z) {
    (void)ot;
    CHECK(*p==6 || *p==8 || *p==9 || *p==12);
    if(expected>=4096) { CHECK(0); return; }
    uint16_t *xy=reference[expected].xy;
    for(unsigned i=0;i<4;++i) {
        unsigned j=*p==6 && i==3 ? 2 : i;
        unsigned offset=*p==6 || *p==8 ? 24+j*16 : 32+j*(*p==12 ? 24 : 16);
        memcpy(xy+2*i,p+offset,4);
        if(*p==9 || *p==12) memcpy(reference[expected].uv+2*i,p+offset-8,4);
        uint8_t *c=p+16+(*p==9 ? 0 : j*(*p==12 ? 24 : 16));
        reference[expected].color[i]=arc_color(c[0],c[1],c[2],c[3]);
    }
    if(!area(xy) && !area(xy+2)) return;
    reference[expected].flat=*p==9 || *p==12;
    reference[expected++].key=z;
}
__attribute__((noinline)) int arc_result(void) { return failures!=0; }
typedef int (*play)(void *,int);
#define ARC_ENTRY(m,id,bytes) extern __attribute__((weak)) int baseline_##m(void *,int), dotr_play_##m(void *,int);
#include "arc_cases.generated.inc"
#undef ARC_ENTRY
static const struct { unsigned id,bytes; play baseline,native; } controllers[]={
#define ARC_ENTRY(m,id,bytes) {id,bytes,baseline_##m,dotr_play_##m},
#include "arc_cases.generated.inc"
#undef ARC_ENTRY
};
static uint32_t scene[0xc320/4], backup[2][0xc320/4];
static uint8_t storage[512*1024] __attribute__((aligned(32)));
/* The camera and RTT destination are controlled. Exercise the real
 * capture, model-key publication and finish on both controller paths. */
#include "dreamcast/battle_flare.h"
static dotr_flare_capture_t flare;
static dotr_flare_fan_t fans[2];
static unsigned snapshots;
int SzDuel_GetUnitModelID(int side,int unit) { return side || unit>1 ? -1 : 30+unit; }
void RhGeom_GetRotXYZMatrix(void *m,void *r) { (void)r;memcpy(m,camera,64); }
void RhGeom_MulMatrixVector(void *d,void *m,void *v) { (void)m;memcpy(d,v,16); }
static int shot(void *arg,const dotr_model_shot_key_t *key) {
    (void)arg;
    CHECK(key->serial && !key->filter && (key->slot==30 || key->slot==31));
    ++snapshots;
    return 0;
}
static void begin_flare(void) {
    dotr_model_shot_sink_t sink={NULL,shot};
    CHECK(!dotr_flare_begin(&flare,fans,2,&sink));
}
static void coincident_bolt(void) {
    float points[5][3];
    struct { int n; float a,begin[3],end[3],*pts; } path={
        4,1,{1,2,3},{1,2,3},points[0]
    };
    seed=1;
    ShFx_Vib2P(&path);
    unsigned actual=seed;
    seed=1;
    for(int i=0;i<9;++i) func_0019A5C8();
    CHECK(seed==actual);
    for(int j=0;j<5;++j) CHECK(!memcmp(path.begin,points[j],sizeof path.begin));
}
int main(void) {
    coincident_bolt();
    dotr_field_packet_buffer_t out={storage,sizeof(storage),0};
    unsigned n=active_case;
    if(n>=sizeof controllers/sizeof *controllers || !controllers[n].baseline ||
       !controllers[n].native || controllers[n].bytes>sizeof scene) {
        CHECK(0);
        return arc_result();
    }
    member=controllers[n].id;
    unsigned bytes=controllers[n].bytes;
    unsigned selector=65536+member, mask=dotr_battle_arc_mask(selector), rng=1;
    int recipe=arc_index(mask);
    if(recipe<0) { CHECK(0); return arc_result(); }
    unsigned skip2=member==35 || member==213 || member==254 || member==534;
    for(unsigned j=0;j<arc_recipes[recipe].count+3u-skip2;++j) {
        CHECK(dotr_battle_pool_service(1,mask)==-EAGAIN);
        CHECK(dotr_battle_arc_begin(&out,0,0,selector)==-ESTALE);
        CHECK(dotr_battle_pool_service(2,mask)==-ESTALE);
    }
    CHECK(!dotr_battle_pool_service(1,mask));
    CHECK(!dotr_battle_pool_service(1,mask));
    CHECK(!!arc.sheets[11].vram==!skip2);
    for(unsigned t=0;t<500;++t) {
        ++ticks;
        seed=rng;expected=filter=black=0;
        memcpy(scene,backup[0],bytes);
        begin_flare();
        int old=controllers[n].baseline(scene,t?-1:0);
        CHECK(!dotr_flare_finish(&flare,old));
        unsigned visible=flare.count, recorded=snapshots;
        dotr_flare_fan_t original[2];
        memcpy(original,fans,sizeof original);
        memcpy(backup[0],scene,bytes);
        unsigned consumed=seed, model=filter, fade=black;
        seed=rng;out.bytes=filter=black=0;
        CHECK(!dotr_battle_arc_begin(&out,0,0,selector));
        memcpy(scene,backup[1],bytes);
        begin_flare();
        int now=controllers[n].native(scene,t?-1:0);
        CHECK(!dotr_flare_finish(&flare,now));
        CHECK(flare.count==visible && !memcmp(original,fans,visible*sizeof(*fans)));
        CHECK(snapshots-recorded==!!flare.key.serial);
        memcpy(backup[1],scene,bytes);
        CHECK(!pool.error && now==old && seed==consumed);
        CHECK(black==fade && filter==model);
        rng=seed;
        CHECK(!memcmp(backup[0],backup[1],bytes));
        CHECK(pool.count==expected);
        if(expected>peak) peak=expected;
        quads+=pool.count;
        for(unsigned i=0;i<pool.count && i<expected;++i) {
            pvr_vertex_t *v=(pvr_vertex_t *)storage+i*4;
            CHECK(v[0].oargb==reference[i].key);
            for(unsigned k=0;k<4;++k) {
                unsigned kind=v[1].oargb&15;
                unsigned j=k;
                if(reference[i].flat) {
                    CHECK(kind<12);
                    unsigned slot=kind%6;
                    unsigned id=slot>=4 ? slot+7 : arc_recipes[recipe].sheets[slot];
                    unsigned width=id>12 && id<16 ? 32 : id==12 ? 256 : 128;
                    unsigned height=id==5 || id==9 || (id>=12 && id<16) ? 128 : 64;
                    /* The renderer rotates UVs, not geometry. Match by
                     * both endpoint and cell, including single-texel spans. */
                    for(j=0;j<4;++j) {
                        if(v[k].x*16!=reference[i].xy[2*j] || v[k].y*16!=reference[i].xy[2*j+1]) continue;
                        if(id>=13 && id<16 && !reference[i].uv[0] && !reference[i].uv[1]) {
                            /* The column carries ST/Q instead of fixed UV. */
                            float u=(j&1 ? 31.5f : 0.5f)/32;
                            float y=(j&2 ? 127.5f : 0.5f)/128;
                            if(v[k].u==u && v[k].v==y && v[k].argb==reference[i].color[j]) break;
                        }
                        float u=(reference[i].uv[2*j]&0x3fff)/16.f+(j&1 ? -0.5f : 0.5f);
                        float y=(reference[i].uv[2*j+1]&0x3fff)/16.f+(j&2 ? -0.5f : 0.5f);
                        if(v[k].u*width==u && v[k].v*height==y && v[k].argb==reference[i].color[j]) break;
                    }
                    CHECK(j!=4);
                } else {
                    CHECK(v[k].argb==reference[i].color[k]);
                    CHECK(v[k].x*16==reference[i].xy[2*k] && v[k].y*16==reference[i].xy[2*k+1]);
                }
            }
        }
        unsigned emitted=pool.count;
        for(unsigned i=0;i<pool.count;++i) {
            pvr_vertex_t *v=(pvr_vertex_t *)storage+i*4;
            if(v[1].oargb>=16) emitted+=2;
        }
        CHECK(!dotr_battle_pool_finish(0));
        unsigned ends=0,vertices=0;
        for(unsigned off=0;off<out.bytes;off+=32) {
            const pvr_vertex_t *v=(const void *)(storage+off);
            if(v->flags==0x80808080) { CHECK(!vertices); continue; }
            CHECK(v->oargb==0);
            ++vertices;
            if(v->flags==PVR_CMD_VERTEX_EOL) {
                CHECK(vertices==3 || vertices==4);
                ++ends;
                vertices=0;
            } else CHECK(v->flags==PVR_CMD_VERTEX);
        }
        CHECK(ends==emitted && !vertices);
        if(out.bytes>peak_bytes) peak_bytes=out.bytes;
        if(failures || now==8) break;
    }
    CHECK(ticks<500 && peak && reads==2*(allocs+1));
    /* A subtractive fan must keep its gradient between both inversions.
     * The short control may not publish even its first header. */
    for(unsigned cut=0;cut<2;++cut) {
        out.bytes=32;
        out.capacity=32+384-32*cut;
        CHECK(!dotr_battle_arc_begin(&out,0,0,selector));
        ripple_point_t p[]={{16,16,1},{16,64,1},{64,16,1},{64,16,1}};
        arc_rect_t disc={.blend=3};
        arc_emit(p,0,&disc,(uint32_t[]){1,2,3,3},0);
        CHECK(dotr_battle_pool_finish(0)==(cut ? -ENOSPC : 0));
        CHECK(out.bytes==(cut ? 32 : 416));
        if(!cut) for(unsigned pass=0;pass<3;++pass) {
            const pvr_vertex_t *v=(const void *)(storage+64+128*pass);
            for(unsigned j=0;j<3;++j) CHECK(v[j].argb==(pass==1 ? j+1 : UINT32_MAX));
        }
    }
    CHECK(!dotr_battle_pool_close() && releases==allocs);
    return arc_result();
}
