/* Real model startup + retail main's 84-slot pass. Observe the duel calls at
 * their boundary; no unit/board, disk or renderer is simulated by these hooks. */
#include "common.h"
#include "battle/model_pack_dc.h"
extern int modelUsePackedFiles,motionBlurMode;
extern u8 motionBlurs[],gMain_ModelData[];
extern Obj_0031ABB0 *D_0031ABB0_1e90b0[];
static unsigned cases, failures, duel_calls, pack;
static u8 *merge_data;
static int merge_test, merge_frees, merge_binds;
static void check(int v) { cases++; failures+=!v; }
#ifndef DOTR_MODEL_DISC
/* Retail default draw (0x1ee648..0x1ee6bc): eight ordered packet
 * consumers. Observe the primitive at submission and vary the cursor at
 * every call. This checks the real callback, not a framebuffer result. */
static int step, next=0x100;
static int advance(int cursor,int valid) {
    check(cursor==next && valid);
    next+=16*(++step);return next;
}
s32 RhText_SetTextureFlush(s32 c) { return advance(c,step==0 || step==2); }
s32 ExFrameBuffer2Texture_Pipe(s32 c,s32 address,s32 frame,void *a,void *b) {
    *(u64 *)a=0x1234;*(u64 *)b=0xfedc;
    return advance(c,step==1 && address==-1 && frame==0 && (u8 *)b==(u8 *)a+8);
}
void *RhBase_MaskFBuffer(void *c,u32 mask) {
    return (void *)advance((int)c,(step==3 && mask==0xff000000u) || (step==7 && !mask));
}
s32 RhBase_SetZBufferMode(s32 c,s32 mode) {
    return advance(c,(step==4 && mode==0) || (step==6 && mode==1));
}
s32 ExSortPrim_Pipe(s32 c,s32 p,s32 ot,s32 z) {
    u64 r[10];__builtin_memcpy(r,(void *)p,sizeof(r));
    check(r[0]==0x00260005 && r[1]==0x42421 && r[2]==0x3f80000080808080ull);
    check(r[3]==0 && r[4]==0x00ffffff71f86bf8ull &&
          r[5]==0x3f6000003f200000ull && r[6]==0x00ffffff8df893f8ull);
    check(r[8]==0x1234 && r[9]==0xfedc);
    return advance(c,step==5 && !ot && !z);
}
#endif
unsigned char *dotr_disc_env(const char *s) {
    return ((pack==1&&!__builtin_strcmp(s,"PACK"))||
            (pack==2&&!__builtin_strcmp(s,"PACKALL")))?(u8 *)"0":NULL;
}
#ifndef DOTR_MODEL_DISC
static u8 heap[84][0x210] __attribute__((aligned(16)));
static int allocated,freed,limit;
int SzMem_Alloc(s32 size) {
    check(size==0x210);
    return allocated<limit?(int)heap[allocated++]:0;
}
void SzMem_Free(s32 p) {
    if (merge_test) { check(p==(s32)merge_data); ++merge_frees; return; }
    check(p==(int)heap[freed++]);
}
#else
extern int printf(const char *,...);
#endif
/* The retail startup table has no active duel cards: 20..31 all select
 * sentinel 999. Still check every board call, including order and arguments. */
static unsigned slot, phase;
void *SzDuel_AddUnit(s32 side,s32 x,s32 z,s32 card,s32 leader) {
    int *record=(int *)(gMain_ModelData+48*slot);
    check(slot>=20 && slot<=31 && !phase && x==record[2] && z==record[3] &&
          card==999 && leader==(slot>=30) && side==(slot>=30?slot-30:slot>=25));
    phase++;duel_calls++;return NULL;
}
s32 SzDuel_SetUnitStatus(s32 side,s32 unit,s32 flag,s32 on) {
    check(side==-1 && unit==(int)slot && flag==4 && on==1 && phase==1);
    phase++;duel_calls++;return 0;
}
s32 SzDuel_SetUnitOpenRate(s32 side,s32 unit,s32 mode,s32 speed) {
    check(side==-1 && unit==(int)slot && mode==0 && speed==255 && phase==2);
    phase++;
    duel_calls++;return 0;
}
s32 SzDuel_SetUnitCtlRateM(s32 side,s32 unit,s32 dir,s32 speed) {
    check(side==-1 && unit==(int)slot && dir==1 && speed==0 && phase==3);
    slot++;phase=0;duel_calls++;return 0;
}
/* Untouched empty slots must never poll pending files or retire a live view/effect. */
s32 SzFile_DoRequestS(void) { check(0); return 0; }
s32 SzView_FreeRequest(s32 a,s32 b) { check(merge_test && a==0 && b==1);return 0; }
s32 SzEffect_Destroy(s32 a) { check(0);return 0; }
extern u16 AlternateCardIds[]; /* linked from the generated retail catalogue */
extern void dotr_model_merge_finish(void *,int,s32 (*)(s32,void *));
#ifdef DOTR_MODEL_RETAIL
extern const u8 dotr_pair[];
/* Event models don't request a card-effect overlay. */
s32 SzEffect_LoadModule(s32 k,s32 c,s32 m,void *p) { check(0); return 0; }
u8 *SzFile_GetEnv(s32 n) { check(0); return NULL; }
#endif
static s32 observe_member(s32 slot,void *data) {
    check(slot==34+merge_binds && data==merge_data+(merge_binds?14016:0));
    ++merge_binds;
    /* Stand in for the node/texture relocator only. Use real model teardown. */
    u8 *obj=(void *)modelSlots[slot];
    *(void **)(obj+0x138)=data;
    *(void **)(obj+0x13c)=(u8 *)data+16;
    return 1;
}
static void check_shared_read(void) {
    static u8 obj[2][0x210] __attribute__((aligned(16)));
    u32 req[9]={0};
    merge_test=1;
#ifdef DOTR_MODEL_DISC
    merge_data=(void *)SzMem_Alloc(28672);
#else
    static u8 buffer[28672] __attribute__((aligned(16)));
    merge_data=buffer;
#endif
    check(merge_data!=NULL);
    if(!merge_data) { merge_test=0; return; }
    __builtin_memset(merge_data,0,28672);
    for(unsigned i=0;i<2;i++) {
        *(u32 *)(merge_data+(i?14016:0))=0x304852;
        modelSlots[34+i]=(void *)obj[i];
        *(s32 *)(obj[i]+0x1ec)=-1;
        obj[i][0x20c]=9; /* Pending, prior ownership bit set. */
    }
    req[3]=0x80000000u; req[4]=28672; req[5]=(u32)merge_data; req[7]=36;
    dotr_model_merge_finish(req,0,observe_member);
    check(!merge_binds && req[5]==(u32)merge_data && !merge_frees &&
          !(obj[0][0x20c]&8) && !(obj[1][0x20c]&8));
#ifdef DOTR_MODEL_RETAIL
    __builtin_memcpy(merge_data,dotr_pair,28672);
    obj[0][0x1f3]=obj[1][0x1f3]=7;
    lSzModel_LoadMergeCB(req,1);
    for(unsigned i=0;i<2;i++) {
        u8 *base=merge_data+(i?14016:0);
        check(*(u8 **)(obj[i]+0x138)==base && *(u8 **)(obj[i]+0x134)==base+176);
        check(*(u32 *)(obj[i]+0x94)==(i?0xba7c8000u:0x3ba7f000u));
        check(*(u32 *)(obj[i]+0x1e4)==0x4197db9du && *(u32 *)(obj[i]+0x178)==
              (u32)base+*(u32 *)(base+12));
    }
    check(!req[5] && !merge_frees);
#else
    dotr_model_merge_finish(req,1,observe_member);
    check(merge_binds==2 && !req[5] && !merge_frees &&
          !(obj[0][0x20c]&9) && !(obj[1][0x20c]&9));
#endif
    obj[0][0x20c]|=8;
    check(!lSzModel_FreeModel(34) && !merge_frees);
    obj[0][0x20c]&=~8;
    check(lSzModel_FreeModel(34) && !merge_frees &&
          *(u32 *)*(void **)(obj[1]+0x138)==0x304852);
    check(lSzModel_FreeModel(35) && lSzModel_FreeModel(34));
#ifndef DOTR_MODEL_DISC
    check(merge_frees==1);
    req[4]=4;req[5]=(u32)merge_data;
    dotr_model_merge_finish(req,1,observe_member);
    check(!req[5] && merge_frees==2);
#endif
    modelSlots[34]=modelSlots[35]=NULL; merge_test=0;
}
__attribute__((noinline)) int dotr_model_result(void) {return failures!=0;}
int main(void) {
    extern s32 *D_00292E80[], D_00292CA0[], D_00292D40[], D_00292DE0[], modelFileOffsets[];
    extern u16 gSzDuel_Camera[];
    extern u8 gSzDuel_DuelData[], gSzDuel_EventData[], gSzDuel_FieldData[];
    u32 fingerprint=2166136261u; unsigned members=0;
    for(unsigned i=0;i<39;i++) {
        check(D_00292DE0[i]<=D_00292D40[i] && D_00292CA0[i]+D_00292D40[i]<=84);
        for(int j=0;j<D_00292DE0[i];j++) {
            fingerprint=(fingerprint^(D_00292CA0[i]+j))*16777619u;
            fingerprint=(fingerprint^(modelFileOffsets[i]+D_00292E80[i][j]))*16777619u;
            members++;
        }
    }
    /* Original MODEL.MRG: (destination slot, absolute RH0 header offset). */
    check(members==255 && fingerprint==0xae0b5203u);
    check((u32)gSzDuel_EventData-(u32)gSzDuel_DuelData==0xfc &&
          (u32)gSzDuel_FieldData-(u32)gSzDuel_DuelData==0x28c);
    check((u32)gSzDuel_CardDefaultCamDist-(u32)gSzDuel_Camera==0x558 &&
          SzDuel_GetCamDist(0)==105 && SzDuel_GetCamDist(853)==584 &&
          SzDuel_GetCamDist(-1)==-1 && SzDuel_GetCamDist(854)==-1);
#ifndef DOTR_MODEL_DISC
    int end=lSzModel_Draw_DefFunc(next);
    check(step==8 && end==0x340 && end==next);
#endif
    for(pack=0;pack<3;pack++) {
        __builtin_memset(modelSlots,0xff,84*4);
        __builtin_memset(motionBlurs,0xa5,32*0x70);
        modelUsePackedFiles=77;motionBlurMode=9;
        check(SzModel_Init()==1 && !motionBlurMode && modelUsePackedFiles==(pack?1:77));
        unsigned bad=0;
        for(int i=0;i<84;i++)bad+=modelSlots[i]!=0;
        for(int i=0;i<32;i++) for(int j=0;j<0x70;j++)
            bad+=motionBlurs[0x70*i+j]!=(j>=0x68&&j<=0x6a?255:j==0x6b?0xa7:0xa5);
        check(!bad);
    }
    check_shared_read();
    check(!SzModel_Create(-1) && !SzModel_Create(84));
#ifndef DOTR_MODEL_DISC
    limit=1;
#endif
    /* Same callback body as production; do not call the model relocator
     * on this synthetic header. Check exactly who retires a rejected read. */
    u32 r[9]={0}; r[3]=0x80000000; r[4]=0x54;
    u32 *h=(u32 *)SzMem_Alloc(0x210); check(h!=NULL);
    if(!h) return 1;
    r[5]=(u32)h; h[0]=0x304852;
    check(dotr_model_accept_pack(r,1,1) && r[5]==(u32)h);
    check(!dotr_model_accept_pack(r,0,1) && r[5]==(u32)h);
    r[3]=0;h[0]=0;
    check(!dotr_model_accept_pack(r,1,1) && r[5]==(u32)h);
    h[0]=0x304852;r[4]=0x53;
    check(!dotr_model_accept_pack(r,1,1) && r[5]==(u32)h);
    r[3]=0x80000000;r[4]=0x54;
    check(!dotr_model_accept_pack(r,1,0) && !r[5]);
    check(!dotr_model_accept_pack(r,1,1) && !r[5]);
#ifndef DOTR_MODEL_DISC
    check(allocated==1 && freed==1);allocated=freed=0;
    limit=7;
    check(!lMain_InitModel2() && allocated==7 && !duel_calls && !modelSlots[7]);
    for(int i=0;i<7;i++)check(SzModel_Destroy(i));
    check(freed==7);allocated=freed=0;limit=84;
#endif
    slot=20;check(lMain_InitModel2());
    check(slot==32 && !phase && duel_calls==48);
    for(int i=0;i<84;i++) {
        u8 *o=(u8 *)modelSlots[i];
        s32 *r=(s32 *)(gMain_ModelData+48*i);
        u32 p[4],q[4];
        check(o && !((u32)o&15) && modelSlots[i]==D_0031ABB0_1e90b0[i]);
        if(!o) continue;
        if(i==7) {
            o[0x20c]|=8;
            check(!SzModel_Destroy(i) && !SzModel_Create(i) && modelSlots[i]==(void *)o);
            o[0x20c]&=~8;
        }
        check(SzModel_GetPos(i,p) && SzModel_GetRot(i,q) &&
              !__builtin_memcmp(p,r+4,16) && !__builtin_memcmp(q,r+8,16));
        check(SzModel_GetModelType(i)==r[0] && SzModel_GetModelNo(i)==r[1]);
        check(*(int *)(o+0x1ec)==-1 && *(s16 *)(o+0x1f0)==0x7fff &&
              o[0x1f2]==255 && (o[0x20c]&15)==7);
        check(SzModel_Destroy(i)==1 && !modelSlots[i] && !SzModel_Destroy(i));
    }
#ifdef DOTR_MODEL_DISC
    printf("DOTR model-startup %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
#endif
    return dotr_model_result();
}
