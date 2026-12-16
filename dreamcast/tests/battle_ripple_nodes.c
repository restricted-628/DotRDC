/* Run the old and selected SH-4 entries in lockstep. Sample the original
 * grid cells and all particle calls BEFORE projection; the separate packet
 * test exercises the actual projector, sorting and PowerVR storage. */
#include "dreamcast/battle_ripple.h"
#include <stdint.h>
#include <string.h>

#define MEMBERS(X) X(b048) X(b204) X(b226) X(b243) X(b253) X(b474) X(b578) X(b604) X(b619) X(b622) X(b639)
#define DECL(m) extern int dotr_play_##m(void *,int), baseline_##m(void *,int);
MEMBERS(DECL)
typedef int (*body)(void *,int);
#define PAIR(m) {baseline_##m,dotr_play_##m},
static body pairs[][2]={MEMBERS(PAIR)};
static uint32_t work[2][0x10000/4], seed;
volatile unsigned failures, frames, grids, sprites, peak;
static unsigned material, additive, cells, digest, bytes;
volatile unsigned difference, expected_word, actual_word;
#define CHECK(expr) do { if(!(expr)) ++failures; } while(0)

void func_00195108(void *p,int n) { memset(p,0,n); }
int func_0019A5C8(void) { seed=seed*1664525u+1013904223u; return seed>>1; }
int SzEffect_GetFrom(void) { return 0; }
int SzEffect_GetTarget(void) { return 1; }
int SzEffect_SetRefID2(int id,int ref,int n) { (void)id;(void)n;return ref; }
int SzEffect_GetModelPos2(int id,void *p) {
    memcpy(p,(float[]){40,10,30+id,1},16); return 0;
}
int SzEffect_GetRef2(int id,int ref,void *p) {
    memcpy(p,(float[]){20,30+id,ref,1},16); return 0;
}
int GGet_ModelPosZSign(int unit) { (void)unit; return 1; }
void RhGeom_UnitMatrix(void *p) {
    memset(p,0,64);
    for(int i=0;i<4;i++) ((float *)p)[5*i]=1;
}
void RhView_GetWorldScreenMatrix(void *m) { RhGeom_UnitMatrix(m); }
void Ex3d_GetLookMatrixWithRoll(void *m) { RhGeom_UnitMatrix(m); }
void GRot_Matrix(void *p,int a,int b) { (void)p;(void)a;(void)b; }
void GVec2RotMat_Z(void *p,void *v) { (void)v; RhGeom_UnitMatrix(p); }
void GSet_RandVector(float *v,float scale) {
    for(int i=0;i<3;i++) v[i]=scale*(func_0019A5C8()%7);
    v[3]=1;
}
float GCalc_Trans(int a,int b,int c) { (void)c; return (float)a/b; }
float RhMath_SinI(int t) { return ((t&65535)-32768)/32768.f; }
float RhMath_CosI(int t) { return RhMath_SinI(t+16384); }
float func_001A6C48(float a,float b) { (void)b;return a*a; }
float func_001A6C60(float a) { return __builtin_sqrtf(a); }
float func_001A6C18(float a,float b) { (void)b;return a; }
void sceVu0AddVector(float *p,float *a,float *b) { for(int i=0;i<4;i++) p[i]=a[i]+b[i]; }
void sceVu0SubVector(float *p,float *a,float *b) { for(int i=0;i<4;i++) p[i]=a[i]-b[i]; }
void sceVu0ScaleVector(float *p,float *a,float b) { for(int i=0;i<4;i++) p[i]=a[i]*b; }
void sceVu0ApplyMatrix(void *p,void *m,void *a) { (void)m; if(p!=a) memcpy(p,a,16); }
void sceVu0TransMatrix(float *p,void *m,void *v) { memcpy(p,m,64); memcpy(p+12,v,16); }
void RhGeom_MulMatrix(void *p,void *m) { memcpy(p,m,64); }

/* Controlled original services; slot zero means mesh, not "no binding". */
unsigned D_0030FF00[16];
int ExGetMyOT(void) { return 1; }
int SzText_LoadRequest(int category,int id) { CHECK(category==5); return id; }
int64_t ExGetAlphaVal(int kind) { return kind; }
int ExAssignAlpha(void *p,int64_t value) { (void)p; additive=value; return 0; }
int ExAssignTexture(void *p,unsigned id,int filter) { (void)p;CHECK(filter==1);material=id;return 0; }
int ExAssignClamp(void *p,int64_t clamp) { (void)p;(void)clamp;return 0; }
void ExSortPrim(void *p,int ot,int key) { (void)p;(void)ot;(void)key;++failures; }
static unsigned word(const void *p,unsigned offset) {
    unsigned v; memcpy(&v,(const uint8_t *)p+offset,4);return v;
}
static void mix(unsigned v) { digest=(digest^v)*16777619u; }
static void particle(const void *p,unsigned x,unsigned y,unsigned kind,uint32_t color) {
    mix(x|(y<<8)|(kind<<16)); mix(color);
    for(unsigned i=0;i<32;i+=4) mix(word(p,i));
    bytes+=96;
}
int Ex3d_RotTransPersAuto(void *p,void *scratch,void *m,void *packet,float *depth) {
    (void)scratch;(void)m;(void)depth;
    /* The old UV fields are 14-bit. The two padding bits in each half
     * are uninitialized stack contents, not texture coordinates. */
    unsigned uv=word(packet,24)&0x3fff3fffu;
    particle(p,(uv&65535)>>4,uv>>20,additive?material:3,word(packet,16));
    return 0;
}
void dotr_ripple_sprite(const void *p,const void *m,unsigned x,unsigned y,unsigned kind,uint32_t color) {
    (void)m;
    ++sprites;
    particle(p,x,y,kind,color);
}

int GRotTransPers_4(void *a,void *b,void *c,void *d,void *m,void *pk,float *depth) {
    (void)b;(void)c;(void)depth;
    CHECK(!material && !additive);
    if(!((cells++%256)%17)) {
        mix(word(pk,16));mix(word(pk,64));
        mix(word(pk,24));mix(word(pk,100)); /* first U and last V */
        mix(word(a,0));mix(word(d,4));mix(word(m,48));
    }
    bytes+=128;
    return 0;
}
void dotr_ripple_grid(const void *p,const void *m,float scroll,uint32_t color) {
    ++grids;
    for(unsigned i=0;i<16;i++) {
        unsigned rgb=color&0xffffff, alpha=color>>24;
        mix(rgb|(((16-i)*alpha>>4)<<24));mix(rgb|(((15-i)*alpha>>4)<<24));
        float u=i/16.f+scroll, v=(i+1)/16.f;
        mix(word(&u,0));mix(word(&v,0));
        mix(word(p,i*18*16));mix(word(p,(i+1)*18*16+4));mix(word(m,48));
    }
    bytes+=256*128;
}

volatile unsigned first_member, first_tick;
__attribute__((noinline)) int burst_result(void) { return failures!=0; }
int main(void) {
    for(unsigned n=0;n<sizeof(pairs)/sizeof(pairs[0]);++n) {
        unsigned rng=123, start_grids=grids, start_sprites=sprites;
        memset(work,0,sizeof(work));
        for(unsigned t=0;t<=800;++t) {
            seed=rng;cells=bytes=digest=0;
            int ref=pairs[n][0](work[0],t?-1:0);
            unsigned expected=digest, consumed=seed, length=bytes;
            seed=rng;bytes=digest=0;
            int actual=pairs[n][1](work[1],t?-1:0);
            CHECK(ref==actual && consumed==seed && expected==digest && length==bytes);
            /* Only the original stores texture handles at 0x10..0x1b. */
            CHECK(!memcmp(work[0],work[1],16));
            CHECK(!work[1][4] && !work[1][5] && !work[1][6]);
            if(memcmp(work[0]+7,work[1]+7,sizeof(work[0])-28)) {
                for(unsigned i=7;i<sizeof(work[0])/4;++i) if(work[0][i]!=work[1][i]) {
                    difference=i*4;expected_word=work[0][i];actual_word=work[1][i];++failures;break;
                }
            }
            if(failures) { first_member=n; first_tick=t; return burst_result(); }
            ++frames;
            if(bytes>peak) peak=bytes;
            rng=seed;
            if(actual==8) break;
            CHECK(t<800);
        }
        CHECK(grids>start_grids && sprites>start_sprites);
    }
    return burst_result();
}
