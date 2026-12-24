/* Actual core card reset, pose, clip and PVR corners. The camera and
 * card database are controlled. No GS packet stream or model scratch. */
#include "common.h"
#include "dreamcast/duel_card_draw.h"
#include "dreamcast/geom_transform.h"
#include "dreamcast/matrix_math.h"

s32 RhBase_GetScreenCenter(s32 *x,s32 *y) { *x=*y=2048; return 0; }
static volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if(!(x)) ++failures; } while(0)
static _Alignas(16) u8 card[0x98];
DuelStateBytes duelState;
_Alignas(16) u8 viewClipPlanes[6*5*sizeof(f32)];
_Alignas(16) f32 D_00291540[4] = {0,0,-1,0};
_Alignas(16) f32 D_00291550[4], D_00291560[4], D_00291570[4], D_00291580[4];

s64 SzGame_GetMode(int which) { return 1; }
s32 SzGame_GetMenuNum(int item) { return 0; }
void *SzDuel_GetMapInfo(int x, int y) { CHECK(0); return NULL; }
u8 SzDuel_GetPlayer(int p) { CHECK(0); return 0; }
int SzPad_Check(int p,int mode,int wanted) { CHECK(0); return 0; }
int Ta_IsUnitControl(int side,int id) { CHECK(0); return 0; }
int Ta_IsUnitHide(int info,int side) { CHECK(0); return 0; }
s32 SzData_ExchSpecial(int a, int b) { return -1; }
s32 SzDuel_GetMsgName(int card) { return 0; }
s32 SzDuel_Kind2Attr(int kind, int fallback) { return fallback; }
s32 SzDuel_GetUnitLevel2(void *p, int base) { return 0; }
void *SzDuel_GetUnitConstEffect2(void *p, int i) { return NULL; }
s32 SzDuel_GetUnitAP2(void *p, int base) { return 0; }
s32 SzDuel_GetUnitDP2(void *p, int base) { return 0; }
s32 Ta_GetParamOfs(int v, int x, int z, int a) { return 0; }
f32 SzView_GetScreenDistance(s32 view) { CHECK(!view); return 200; }
float Ex3d_GetLookVector(void *v) { __builtin_memset(v,0,16); return 0; }
void Ex3d_GetPointOnScreen(void *v, float x, float y) {
    float p[4]={x,y,200,1};
    __builtin_memcpy(v,p,sizeof p);
}
int dotr_rhview_card_lens(dotr_card_lens_t *lens) {
    *lens = (dotr_card_lens_t){200,200,320,240};
    return 1;
}
void RhView_GetWorldViewMatrix(void *m) { RhGeom_UnitMatrix(m); }
void RhView_GetViewScreenMatrix(void *out) {
    f32 matrix[16]={200,0,0,0, 0,200,0,0, 2048,2048,0,1, 0,0,1,0};
    __builtin_memcpy(out,matrix,sizeof(matrix));
}
void dotr_geom_transform_batch(void *o, const void *m, const void *v, int count) {
    CHECK(count == 4);
    dotr_multiply(o, m, v);
}
void dotr_geom_sincos_xyz(dotr_geom_sincos_t r[3], const int a[3]) {
    for(int i=0;i<3;++i) r[i]=(dotr_geom_sincos_t){0,a[i]==0x8000?-1:1};
}
float RhMath_SinI(int a) { CHECK(!a); return 0; }
float RhMath_CosI(int a) { CHECK(!a); return 1; }

static void planes(float threshold) {
    float p[6][5] = {{0}};
    for(int i=0;i<6;++i) p[i][4]=1;
    p[0][0]=p[0][1]=1;
    p[0][3]=-threshold;
    __builtin_memcpy(viewClipPlanes,p,sizeof(p));
}

__attribute__((noinline)) int dotr_card_node_result(void) { return failures!=0; }
int main(void) {
    dotr_duel_card_draw_t draw = {0};
    for(int wide=0;wide<=1;++wide) for(int clip=0;clip<=1;++clip)
    for(int plane=0;plane<5;++plane) {
        f32 w=wide?128:60, h=wide?184:90;
        f32 thresholds[]={-512,-h,0,h,512};
        int clipped[]={4,5,4,3,0};
        int n=clip?clipped[plane]:4;
        planes(thresholds[plane]);
        CHECK(SzDuel_ClearDrawCard(card));
        card[0x81]=wide?0x10:0;
        card[0x83]=0xb0;
        __builtin_memset(card+0x48,0x65,0x30);
        CHECK(dotr_duel_card_screen(card,clip,0,0)==1);
        CHECK(*(u16 *)(card+0x82)==(0xb000|n));
        CHECK(dotr_duel_capture_card_draw(NULL,card,&draw)==(n!=0));
        for(int i=0x48;i<0x78;++i) CHECK(card[i]==0x65);
        if(n) CHECK(draw.count==n && draw.material.large==wide);
        /* Both module and ordinary captures now project from view space. */
        CHECK(SzDuel_GetCardNodeOnScreen(card,clip,0,0)==1);
        dotr_duel_card_draw_t module;
        CHECK(dotr_duel_capture_effect_card_draw(NULL,card,&module)==(n>=3));
        const dotr_card_vertex_t *v = *(dotr_card_vertex_t **)(card+0x78);
        for(int i=0;i<n;++i) {
            const dotr_duel_card_corner_t c = draw.corners[i];
            CHECK(__builtin_fabsf(c.x-module.corners[i].x) < 0.001f);
            CHECK(__builtin_fabsf(c.y-module.corners[i].y) < 0.001f);
            CHECK(c.reciprocal_w==1.0f/200 && c.argb==0xffffffff);
            CHECK(c.u==v[i].u*512 && c.v==v[i].v*512);
        }
    }

    planes(-512);
    for(int split=0;split<2;++split) {
        CHECK(SzDuel_ClearDrawCard(card));
        *(s32 *)(card+16)=0;
        *(float *)(card+8)=400;
        card[0x81]=split?0xa0:0x80;
        card[0x40]=0; card[0x41]=32; card[0x42]=64; card[0x43]=128;
        CHECK(dotr_duel_card_world(card,1)==1);
        CHECK(dotr_duel_capture_card_draw(NULL,card,&draw)==1 && draw.count==4);
        CHECK(draw.corners[0].argb==0xff804000);
        CHECK(draw.corners[0].x==290 && draw.corners[0].y==285);
        CHECK(dotr_duel_capture_rule_card(NULL,card,&draw)==1 && draw.corners[0].argb==0xffffffff);
    }
    CHECK(dotr_duel_capture_map_reward(2,0,0,&draw)<0);
    for(int side=0; side<2; ++side) {
        planes(-512);
        CHECK(dotr_duel_capture_map_reward(side,-40,0,&draw)==1);
        CHECK(draw.count==4 && draw.material.large && draw.material.face==DOTR_CARD_BACK);
        CHECK(draw.material.skin==8+side && draw.corners[0].x==216 && draw.corners[0].y==332);
        CHECK(draw.corners[0].argb==0xffffffff && draw.corners[0].reciprocal_w==1.0f/200);
        CHECK(dotr_duel_capture_map_reward(side,40,0x8000,&draw)==1);
        CHECK(draw.count==4 && draw.material.face==DOTR_CARD_BLANK && draw.material.skin==7);
        planes(-128);
        CHECK(!dotr_duel_capture_map_reward(side,-512,0,&draw));
    }
    CHECK(dotr_duel_card_screen(card,0,-3000,0)==1);
    CHECK(dotr_duel_capture_card_draw(NULL,card,&draw)==1 && draw.corners[0].x<0);
    dotr_duel_card_draw_t before=draw;
    dotr_card_vertex_t *v=*(dotr_card_vertex_t **)(card+0x78);
    v[2].position[2]=0;
    CHECK(dotr_duel_capture_card_draw(NULL,card,&draw)<0);
    CHECK(!__builtin_memcmp(&draw,&before,sizeof(draw)));
    /* A nonconvex, alternating ring would generate 15 corners. */
    static _Alignas(16) dotr_card_vertex_t a[11], b[11];
    planes(0);
    for(int i=0;i<10;++i) a[i].position[0]=i&1 ? 1 : -1;
    b[10].position[0]=1234;
    CHECK(dotr_card_clip(10,a,b)<0 && b[10].position[0]==1234);
    CHECK(dotr_card_clip(11,a,b)<0 && dotr_card_clip(4,a,a)<0);
    /* Projected overlay nodes: live W versus fixed afterimage priority. */
    static _Alignas(16) float vertices[3][12];
    for(unsigned i=0;i<3;++i) vertices[i][2]=2.f+i;
    *(void **)(card+0x78)=vertices;
    *(u16 *)(card+0x82)=3;
    dotr_duel_card_material_t material={0};
    CHECK(dotr_duel_capture_bound_card_draw(&material,card,0,&draw)==1 && draw.count==3);
    for(unsigned i=0;i<3;++i) CHECK(draw.corners[i].reciprocal_w==1.f/(2.f+i));
    for(unsigned depth=0xfffffe;depth<=0xffffff;++depth) {
        CHECK(dotr_duel_capture_bound_card_draw(&material,card,depth,&draw)==1);
        for(unsigned i=0;i<3;++i) CHECK(draw.corners[i].reciprocal_w==depth*0x1p-24f);
    }
    before=draw;
    vertices[2][2]=0;
    CHECK(dotr_duel_capture_bound_card_draw(&material,card,0xffffff,&draw)<0);
    CHECK(!__builtin_memcmp(&draw,&before,sizeof(draw)));
    return dotr_card_node_result();
}
