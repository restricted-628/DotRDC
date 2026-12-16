/* Compare all six original controllers with the native draw boundary.
 * Controlled game endpoints; graphics packet checks live in battle_burst.c. */
#include "dreamcast/battle_burst.h"
#include <string.h>

volatile unsigned failures, cases, frames, draws, peak, first, member, tick;
#define CHECK(e) do { ++cases; if(!(e)) { if(!failures) first=__LINE__; ++failures; } } while(0)
static unsigned seed;
static float camera[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
int func_0019A5C8(void) { seed=seed*1664525u+1013904223u;return seed>>1; }
void func_00195108(void *p,int n) { CHECK(n<=65536);memset(p,0,n); }
int SzEffect_GetFrom(void) { return 0; }
int SzEffect_GetTarget(void) { return 1; }
int SzEffect_GetModelPos2(int id,float *p) { p[0]=id;p[1]=1;p[2]=4;p[3]=1;return 0; }
int SzEffect_GetPos2(int w,int id,float *p) { (void)w;return SzEffect_GetModelPos2(id,p); }
int SzEffect_SetRefID2(int unit,int ref,int id) { (void)unit;(void)id;return ref; }
int SzEffect_GetRef2(int unit,int ref,float *p) { return SzEffect_GetModelPos2(unit+ref,p); }
int SzEffect_InqDuelResult(void) { return 1; }
int SzEffect_SetModelFilterX(int a,int b,int c) {(void)a;(void)b;(void)c;return 0;}
void SzEffect_SetBlackOutForBattle(int a) {(void)a;}
void Ex3d_GetLookMatrixWithRoll(void *m) { memcpy(m,camera,64); }
void RhGeom_UnitMatrix(void *m) { memcpy(m,camera,64); }
void RhView_GetWorldScreenMatrix(void *m) { memcpy(m,camera,64); }
void RhGeom_MulMatrix(void *m,void *b) { memcpy(m,b,64); }
float RhMath_SinI(int a) { return ((a&65535)-32768)/32768.f; }
float RhMath_CosI(int a) { return RhMath_SinI(a+16384); }
float func_001A6970(float f) { return __builtin_fabsf(f); }
void GRot_Matrix(void *m,int a,int b) { (void)a;(void)b;memcpy(m,camera,64); }
void GSet_RandVector(float *p,float scale) {
    for(unsigned i=0;i<3;++i) p[i]=(func_0019A5C8()%11)*scale;
    p[3]=1;
}
int GGet_ModelPosZSign(int i) { return i?1:-1; }
float GCalc_Trans(int f,int length,int power) { (void)power;return (float)f/length; }
float GCalc_Decrease(float v,float a,float b) { return (b-v)/(b-a); }
float GCalc_Increase(float v,float n) { return v/n; }
int GWithin_LimitsI(int v,int a,int b) { return v<a?a:v>b?b:v; }

float D_0028BC10[4][32][3];
uint16_t D_28BBF0[64][4];
uint8_t D_0030FF00[64];
static uint8_t sheet,additive;
void *ExGetMyOT(void) { return NULL; }
int SzText_LoadRequest(int category,int id) { CHECK(category==5);return id+1; }
int64_t ExGetAlphaVal(int mode) { return mode; }
int ExAssignAlpha(void *p,int64_t a) { (void)p; additive=a;return 0; }
int ExAssignClamp(void *p,int64_t a) { (void)p;CHECK(a==5);return 0; }
int ExAssignTexture(void *p,int t,int mode) { (void)p;CHECK(mode==1);sheet=t-1;return 0; }
static struct { dotr_burst_t style; float a[3],b[3]; int front; } original[2048];
static unsigned used,indexed;
/* B261's baseline passes &p0 for two separate automatic variables.
 * Observe the last two AddVector destinations, not compiler stack order. */
extern void sceVu0AddVector(void *,void *,void *);
static float *previous_sum,*last_sum;
volatile unsigned split_pairs;
void baseline_sum(float *out,void *a,void *b) {
    sceVu0AddVector(out,a,b);
    previous_sum=last_sum;
    last_sum=out;
}
int Ex3d_RotTransPersAuto(float *p,void *work,void *m,void *pk,float *depth) {
    (void)work;(void)m;
    if(used>=2048) { CHECK(0);return 0; }
    dotr_burst_t *s=&original[used].style;
    uint8_t *q=pk;
    memcpy(&s->c,q+16,4);
    memcpy(&s->u0,q+24,4);
    memcpy(&s->u1,q+40,4);
    s->u0&=16383;s->u1&=16383;s->v0&=16383;s->v1&=16383;
    s->sheet=sheet;s->additive=additive;
    memcpy(original[used].a,p,12);
    float *end=p+4;
    if(member==2) {
        CHECK(p==previous_sum && last_sum!=p && last_sum);
        if(last_sum!=end) ++split_pairs;
        end=last_sum;
    }
    memcpy(original[used].b,end,12);
    p[3]=end[3]=1;
    *depth=10;
    return 1;
}
void ExSortPrim(void *p,int ot,int key) {
    (void)p;(void)ot;
    original[used++].front=key==0;
}
void dotr_battle_burst(const dotr_burst_t *s,const void *a,const void *b,const void *mat,int front) {
    (void)mat;
    CHECK(indexed<used);
    if(indexed>=used) return;
    unsigned n=indexed++;
    CHECK(!memcmp(s,&original[n].style,sizeof(*s)));
    CHECK(!memcmp(a,original[n].a,12) && !memcmp(b,original[n].b,12));
    CHECK(front==original[n].front);
}

typedef int (*play_t)(void *,int);
#define ENTRY(m) extern int baseline_##m(void *,int),dotr_play_##m(void *,int)
ENTRY(b100);ENTRY(b141);ENTRY(b261);ENTRY(b587);ENTRY(b599);ENTRY(b643);
#define PAIR(m) {baseline_##m,dotr_play_##m}
static play_t play[][2]={PAIR(b100),PAIR(b141),PAIR(b261),PAIR(b587),PAIR(b599),PAIR(b643)};
static uint8_t work[2][65536] __attribute__((aligned(32)));
__attribute__((noinline)) int burst_node_result(void) { return failures!=0; }
int main(void) {
    for(int i=0;i<64;++i) for(int j=0;j<4;++j)
        D_28BBF0[i][j]=(i*32+j*16)%2048;
    for(int i=0;i<4;++i) for(int j=0;j<32;++j) for(int k=0;k<3;++k)
        D_0028BC10[i][j][k]=(i+k+j)*0.125f;
#ifndef BURST_FIRST
#define BURST_FIRST 0
#endif
    for(member=BURST_FIRST;member<6;++member) {
        seed=42;
        for(tick=0;tick<600;++tick) {
            used=indexed=0;
            unsigned start=seed;
            int result=play[member][0](work[0],tick?-1:0);
            unsigned end=seed;
            seed=start;
            CHECK(result==play[member][1](work[1],tick?-1:0));
            CHECK(seed==end && used==indexed);
            if(failures) return burst_node_result();
            ++frames;
            draws+=used;
            if(used>peak) peak=used;
            if(result==8) break;
        }
        CHECK(tick<600);
    }
    CHECK(draws>0);
    return burst_node_result();
}
