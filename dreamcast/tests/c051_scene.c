#include "../../src/mod/c051.c"

static volatile unsigned failures, cases;
static _Alignas(16) struct { u8 pre[16], scene[0x4b0], post[16]; } arena;
static int owner, draws, sorted, setups;
#ifndef DOTR_C051_REAL_PACKETS
static u8 ot, tex;
u8 *ExGetMyOT(void) { return &ot; }
s32 SzText_LoadRequest(s32 cat, s32 id) { failures += cat!=4 || id!=15; return (s32)&tex; }
#else
_Alignas(16) u8 mainDrawList[16];
_Alignas(16) u64 gsRegisterSets[2][7][2];
static _Alignas(16) u64 texture[10], packets[2048];
static u64 slots[4096];
static u64 *cursor;
static u64 *first;
s32 RhBase_GetVifPacketArea(void) { return (s32)cursor; }
void RhBase_SetVifPacketArea(s32 p) { cursor=(u64 *)p; }
void RhBase_GetZBufInfo(void *out) { (void)out; ++failures; }
char *SzMem_StrDup(char *p) { ++failures; return p; }
void SzMem_Free(s32 p) { (void)p; ++failures; }
static void observe_packets(void) {
    /* Traverse the bound ordering table, not just sequential allocations. */
    u64 *p=(u64 *)(u32)(packets[32]>>32);
    while(p!=cursor && sorted<31) {
        if(p<first || p+38>cursor || (u16)p[0]!=18) { ++failures; break; }
        failures += ((p[0]>>24)&255)!=0x20 || p[8]!=0x8000000048ULL || p[9]!=0x42;
        failures += p[10]!=texture[6] || p[11]!=6 || p[12]!=(texture[8]&~0x1e0ULL) || p[13]!=0x14;
        int xyz=0;
        for(int i=14;i<38;i+=2) if(p[i+1]==4) {
            u16 x=p[i],y=p[i]>>16;
            failures += x<31000 || x>34500 || y<31000 || y>34500; ++xyz;
        }
        failures += xyz!=4; ++sorted; p=(u64 *)(u32)(p[0]>>32);
    }
    failures += p!=cursor || cursor-first!=38*sorted;
}
#endif
void func_00195108(void *p, s32 n) { __builtin_memset(p,0,n); }
#ifndef DOTR_C051_REAL_GEOMETRY
f32 func_001A6A88(f32 x) { return x; }
#endif
s32 SzDuel_GetTurnOwner(void) { return owner; }
s32 SzEffect_GetTarget(void) { return 0x103; }
s32 SzEffect_GetCardPos2(s32 unit, void *out) {
    failures += unit!=0x103;
    __builtin_memset(out,0,16); return 1;
}
s32 SzDuel_GetUnitPos(s32 side, s32 unit, f32 *out) {
    failures += side!=1 || unit!=3;
    out[0]=10; out[1]=20;
#ifdef DOTR_C051_REAL_GEOMETRY
    out[2]=-4000;
#else
    out[2]=30;
#endif
    return 1;
}
#ifndef DOTR_C051_REAL_GEOMETRY
void RhView_GetWorldScreenMatrix(void *m) { (void)m; }
void RhGeom_GetScaleRotXYZTransMatrix(void *dst, void *s, void *r, void *v) {
    f32 *pos=v; failures += dst!=arena.scene || s!=0 || r!=0 ||
                             pos[0]!=10 || pos[1]!=20 || pos[2]!=30;
}
void RhGeom_MulMatrix(void *d, void *s) { (void)d;(void)s; }
#else
s32 RhBase_GetScreenSize(s32 *x,s32 *y){*x=640;*y=448;return 1;}
s32 RhBase_GetScreenCenter(s32 *x,s32 *y){*x=2048;*y=2048;return 1;}
s32 RhBase_GetZMinMax(s32 *x,s32 *y){*x=1;*y=0xffffff;return 1;}
f32 RhBase_GetAspectY(s32 *p){(void)p;return 1;}
#endif
#ifndef DOTR_C051_REAL_PACKETS
s32 ExAssignAlpha(void *p,s64 a) { (void)p;(void)a; ++setups; return 1; }
s32 ExAssignTexture(void *p,void *t,s32 m) { (void)p; failures += t!=&tex || m!=0; return 1; }
#ifndef DOTR_C051_REAL_GEOMETRY
s32 Ex3d_RotTransPersAuto(void *v,void *w,void *m,void *p,f32 *depth) {
    (void)v;(void)m;(void)p; failures += w!=(void *)SCRATCHPAD_ADDR;
    *depth=8; ++draws; return 1;
}
void ExSortPrim(void *p,s32 o,s32 z) { (void)p; failures += o!=(s32)&ot || z!=8; ++sorted; }
#else
void ExSortPrim(void *p,s32 o,s32 z) {
    u64 regs; u16 count; int xyz=0;
    failures += o!=(s32)&ot || z<3700 || z>4300;
    __builtin_memcpy(&regs,(u8 *)p+8,8); __builtin_memcpy(&count,p,2);
    for(int i=0;i<count;++i,regs>>=4) if((regs&15)==4) {
        u16 x,y; __builtin_memcpy(&x,(u8 *)p+16+i*8,2);
        __builtin_memcpy(&y,(u8 *)p+18+i*8,2);
        failures += x<31000 || x>34500 || y<31000 || y>34500;
        ++xyz;
    }
    failures += xyz!=4;
    ++sorted;
}
#endif
#endif
__attribute__((noinline)) int dotr_scene_result(void) { return failures!=0; }
int main(void) {
    Scene_c051_01E00590 *g=(void *)arena.scene;
#ifdef DOTR_C051_REAL_GEOMETRY
    _Alignas(16) u8 view[0x90]={0};
    RhGeom_Init(); RhView_Init(); RhView_GetCurView(view); RhView_Set(view);
#endif
#ifdef DOTR_C051_REAL_PACKETS
    texture[6]=0x123456789abcdef0ULL; texture[8]=0xabc1234ULL;
    SzText_Init(); failures += !SzText_AddFile(4,15,NULL,(s32)texture);
#endif
    for(owner=0;owner<=1;++owner) {
        __builtin_memset(&arena,0xa5,sizeof(arena));
        failures += dotr_c051_step(g,5)!=0 || g->id!=5 || g->count!=36 || g->clock!=0;
        for(int frame=1;frame<=36;++frame) {
            draws=sorted=setups=0;
#ifdef DOTR_C051_REAL_PACKETS
            cursor=packets; ExClearOt(mainDrawList,(s32)slots,12); first=cursor;
#endif
            int status=dotr_c051_step(g,-1);
            int ring=frame>=3 && frame<=19, bands=frame>=3 && frame<=25 ? 6:0;
            failures += status!=(frame==36?8:(frame>=20 && frame<=33 ? 2:0));
            failures += g->count!=36-frame || g->clock!=frame;
#ifdef DOTR_C051_REAL_PACKETS
            ExBindPrim(mainDrawList);
            if (cursor!=first) observe_packets();
#else
            failures += setups!=ring+bands;
#endif
            failures += sorted!=24*ring+bands;
#ifndef DOTR_C051_REAL_GEOMETRY
            failures += draws!=sorted;
#endif
            if(frame==3) for(int j=0;j<7;++j) {
                Slot_c051_01E00800 *node=(void *)&g->node[j];
                failures += node->used!=j+1 || !node->arg || !node->cb;
                failures += node->f18!=(j==0?30:((j<=3)==(owner==0)?15:30));
            }
            ++cases;
        }
        for(int i=0;i<16;++i) failures += arena.pre[i]!=0xa5 || arena.post[i]!=0xa5;
    }
    return dotr_scene_result();
}
