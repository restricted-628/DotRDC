/* Real model startup + retail main's 84-slot pass. Observe the duel calls at
 * their boundary; no unit/board, disk or renderer is simulated by these hooks. */
#include "common.h"
#include "battle/model_pack_dc.h"
#include "dreamcast/viewer_models.h"
#include "dreamcast/practice_model_groups.h"
#include "dreamcast/model_frame.h"
#include "dreamcast/file_disc.h"
#include <errno.h>
extern int motionBlurMode;
extern u8 motionBlurs[],gMain_ModelData[];
extern Obj_0031ABB0 *D_0031ABB0_1e90b0[];
static unsigned cases, failures, duel_calls;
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
#if !defined(DOTR_MODEL_RETAIL) && !defined(DOTR_MODEL_DISC)
static unsigned frees, deleted, effects;
void *SzText_GetItem(s32 a,s32 b) { check(!a && !b); return NULL; }
u8 SzGame_GetFrameSpeed(void) { return 2; }
s32 SzText_Free(s32 a,s32 b) {
    static const int category[]={0,0,7,8}, item[]={5,6,-1,-1};
    check(a==category[frees%4] && b==item[frees%4]); ++frees; return 1;
}
s32 SzDuel_DelUnit(s32 side,s32 unit) {
    check(side==deleted%2 && unit==1+(deleted%20)/2); ++deleted; return 1;
}
s32 SzEffect_LoadModule(s32 k,s32 c,s32 m,void *p) {
    check(k==1 && !c && !m && !p);
    return ++effects>1;
}
void *dotr_file_queue_model(const char *path,int owner,void *dst,int cap,int off,
                            int bytes,dotr_file_owned_complete_t cb,int arg) {
    check(0); return NULL;
}
int dotr_file_read_exact_owned(const char *p,unsigned n,int group,dotr_file_owned_complete_t cb,int arg) {
    check(0); return -EIO;
}
int dotr_title_state_matches(const void *p,size_t n) { check(0); return 0; }
s32 unexpected_legacy_bind(s32 i,void *p) { check(0); return 0; }
static void viewer_bookings(void) {
    static const dotr_model_node_sphere_t root = {.center={1,2,3},.radius=45};
    const dotr_model_node_sphere_t *roots[] = {&root,&root,&root,&root,&root,&root};
    uint32_t frames[] = {61,0,601,151,4001,601};
    uint32_t nodes[] = {131,1,2,11,3,2};
    float pivot[3] = {1, 2, -3}, center[4];
    const int slots[] = {29,34,35,36,37,38};
    check(dotr_szmodel_viewer_supported(0) && !dotr_szmodel_viewer_supported(1));
    check(!dotr_szmodel_viewer_supported(0x2e1) && !dotr_szmodel_viewer_supported(0x356));
    check(dotr_szmodel_viewer_reserve(1)==-ENOENT);
    u8 *last=(u8 *)modelSlots[73];
    last[0x20c]|=8;
    check(dotr_szmodel_viewer_reserve(0)==-EAGAIN && !frees && !deleted);
    last[0x20c]&=~8;
    check(!dotr_szmodel_viewer_reserve(0) && frees==4 && deleted==20);
    check(!SzModel_Preset(29,-1,1) && !SzModel_Destroy(37) && !SzModel_LoadMerge(4,1,0));
    check(!SzModel_IsModelStandby(29) && !SzModel_GetModelNo(29));
    for(int i=34;i<74;++i) {
        check(SzModel_GetModelNo(i)==(i<40?i+66:999));
        check(!SzModel_IsModelStandby(i) && !(((u8 *)modelSlots[i])[0x20c]&4));
    }
    check(dotr_szmodel_viewer_retire(1)==-ESTALE);
    check(!dotr_szmodel_viewer_retire(0));
    check(!dotr_szmodel_viewer_reserve(0));
    frames[5]--;
    check(dotr_szmodel_viewer_publish(0,pivot,roots,nodes,frames)==-EBADMSG && !effects);
    frames[5]++;
    nodes[0]--;
    check(dotr_szmodel_viewer_publish(0,pivot,roots,nodes,frames)==-EBADMSG && !effects);
    nodes[0]++;
    check(dotr_szmodel_viewer_publish(0,pivot,roots,nodes,frames)==-EIO && effects==1);
    for(int i=0;i<6;++i) check(!SzModel_IsModelStandby(slots[i]));
    check(!dotr_szmodel_viewer_publish(0,pivot,roots,nodes,frames) && effects==2);
    pivot[0]=77;
    check(SzModel_GetCenterOfs(29,center) && center[0]==1 && center[1]==2 && center[2]==-3 && center[3]==1);
    check(!SzModel_GetCenterOfs(35,center) && !lSzModel_GetGNode(29,1,NULL));
    for(int i=0;i<6;++i) {
        int id=slots[i];
        check(SzModel_IsModelStandby(id) && SzModel_GetRadius(id)==45);
        check(SzModel_GetRefNum(id)==nodes[i]);
        check(SzModel_SetAnimDirect(id,0)==(frames[i]!=0));
        if(frames[i]) check(modelSlots[id]->vals[0]==frames[i]);
    }
    check(!SzModel_IsModelStandby(39));
    merge_test=1;
    check(!dotr_szmodel_viewer_retire(0));
    merge_test=0;
    for(int i=0;i<6;++i)
        check(!SzModel_IsModelStandby(slots[i]) && SzModel_GetModelNo(slots[i])==999 &&
              !SzModel_SetAnimDirect(slots[i],0));
    check(SzModel_Preset(29,-1,1) && SzModel_GetModelNo(29)==1);
}

static void map_bookings(void) {
    static const dotr_model_node_sphere_t root = {.center={1,2,3},.radius=45};
    dotr_battle_slot_t slots[DOTR_MAP_COUNT]={0};
    u8 *last=(u8 *)modelSlots[73];
    unsigned before=deleted;
    merge_test=1;
    last[0x20c]|=8;
    check(dotr_szmodel_map_reserve(slots)==-EAGAIN && deleted==before);
    last[0x20c]&=~8;
    check(SzModel_Preset(30,-1,60));
    check(!dotr_szmodel_map_reserve(slots) && SzModel_GetModelNo(30)==60);
    check(!dotr_szmodel_map_retire(slots));
    check(!dotr_szmodel_map_reserve(slots));
    check(dotr_szmodel_viewer_reserve(0)==-EBUSY);
    check(!SzModel_LoadMerge(3,4,0) && !SzModel_Preset(34,-1,999) && !SzModel_Destroy(73));
    for(unsigned i=0;i<40;++i) {
        int slot=DOTR_MAP_FIRST+i;
        check(SzModel_GetModelNo(slot)==(i<DOTR_MAP_COUNT?200+i:999));
        check(!SzModel_IsModelStandby(slot) && !(((u8 *)modelSlots[slot])[0x20c]&4));
        if(i<DOTR_MAP_COUNT) {
            unsigned frames=i==6?301:i==7?601:0;
            slots[i]=(dotr_battle_slot_t){&root,200+i,frames?3:1,frames};
        }
    }
    slots[31].number++;
    check(dotr_szmodel_map_publish(slots,slots)==-EBADMSG && !SzModel_IsModelStandby(34));
    slots[31].number--;
    check(!dotr_szmodel_map_publish(slots,slots));
    for(unsigned i=0;i<DOTR_MAP_COUNT;++i) {
        int slot=DOTR_MAP_FIRST+i;
        check(SzModel_IsModelStandby(slot) && SzModel_GetRadius(slot)==45);
        check(SzModel_GetRefNum(slot)==slots[i].nodes);
        check(SzModel_GetAnimFrameMax(slot,0)==(int)slots[i].frames-1);
    }
    check(dotr_szmodel_map_retire(&root)==-ESTALE);
    check(!dotr_szmodel_map_retire(slots));
    for(int i=34;i<74;++i)
        check(!SzModel_IsModelStandby(i) && SzModel_GetModelNo(i)==999);
    check(dotr_szmodel_event_reserve(slots,1)==-EINVAL);
    check(!dotr_szmodel_event_reserve(slots,0) && SzModel_GetModelNo(30)==60);
    for(unsigned i=0;i<DOTR_LATE_STONE_COUNT;++i)
        slots[i]=(dotr_battle_slot_t){&root,i,i==3?2:1,i==3?501:i==4?100:0};
    check(!dotr_szmodel_map_publish(slots,slots));
    check(SzModel_GetAnimFrameMax(37,0)==500 && SzModel_GetAnimFrameMax(38,0)==99);
    check(!dotr_szmodel_map_retire(slots));
    check(SzModel_Preset(30,-1,999));
    merge_test=0;
}
static void battle_bookings(void) {
    extern u8 gSzDuel_StageData[];
    extern s16 gSzDuel_RingData[];
    static const dotr_model_node_sphere_t root = {.center={1,2,3},.radius=52};
    dotr_battle_slot_t slots[DOTR_BATTLE_COUNT]={0};
    unsigned initial_frees=frees,initial_deleted=deleted;
    u8 saved[DOTR_PRACTICE_BOARD_COUNT][0x210];
    for(unsigned j=0;j<DOTR_PRACTICE_BOARD_COUNT;++j) {
        int slot=dotr_board_slot_number(j);
        SzModel_SetDrawFlag(slot,j%3==0);
        __builtin_memcpy(saved[j],modelSlots[slot],sizeof saved[j]);
    }
    check(dotr_szmodel_publish_battle(slots,10,slots)==-EINVAL);
    for(unsigned stage=0;stage<10;++stage) {
        for(int i=0;i<DOTR_BATTLE_COUNT;++i) {
            unsigned n=i ? ((s16*)gSzDuel_StageData)[stage*12+i-1] : gSzDuel_RingData[0];
            slots[i]=(dotr_battle_slot_t){.number=n};
            if(n!=999) {
                slots[i].root=&root;
                slots[i].nodes=1;
                if(i==1 && stage==4) slots[i].frames=2000;
            }
        }
        ++slots[12].number;
        check(dotr_szmodel_publish_battle(slots,stage,slots)==-ESTALE);
        --slots[12].number;
        slots[1].root=NULL;
        check(dotr_szmodel_publish_battle(slots,stage,slots)==-EBADMSG);
        slots[1].root=&root;
        ((u8*)modelSlots[19])[0x20c]|=8;
        check(dotr_szmodel_publish_battle(slots,stage,slots)==-EBUSY);
        ((u8*)modelSlots[19])[0x20c]&=~8;
        check(dotr_szmodel_battle_stage()==-1 && SzModel_GetModelNo(7)==999);
        check(!dotr_szmodel_publish_battle(slots,stage,slots));
        check(dotr_szmodel_battle_stage()==(int)stage);
        check(!SzModel_Init() && !SzModel_Create(7));
        check(dotr_szmodel_publish_battle(saved,stage,slots)==-EBUSY);
        check(dotr_szmodel_retire_battle(saved)==-ESTALE);
        check(!SzModel_Preset(7,-1,123) && !SzModel_Destroy(8));
        check(!SzModel_Preset(0,-1,999) && !SzModel_Destroy(83));
        check(!SzModel_LoadMerge(2,stage,1));
        check(dotr_szmodel_next_pending(7)<0 || dotr_szmodel_next_pending(7)>=20);
        /* SzBattle_Init hides the board, then enables the stage and ring. */
        for(unsigned j=0;j<DOTR_PRACTICE_BOARD_COUNT;++j)
            SzModel_SetDrawFlag(dotr_board_slot_number(j),0);
        for(int i=0;i<DOTR_BATTLE_COUNT;++i) {
            int slot=i+7,booked=slots[i].number!=999;
            SzModel_SetDrawFlag(slot,1);
            check(SzModel_GetModelNo(slot)==slots[i].number);
            check(!!SzModel_IsModelDisp(slot)==booked);
            check(!!SzModel_IsModelStandby(slot)==booked);
            check(!booked || SzModel_GetRadius(slot)==52);
            check(SzModel_GetAnimFrameMax(slot,0)==(slots[i].frames?1999:-1));
        }
        check(!dotr_szmodel_retire_battle(slots));
        check(dotr_szmodel_battle_stage()==-1 && dotr_szmodel_retire_battle(slots)==-ESTALE);
        for(int i=7;i<20;++i) {
            check(SzModel_GetModelNo(i)==999 && !SzModel_IsModelDisp(i));
            check(!SzModel_IsModelStandby(i) && SzModel_GetAnimFrameMax(i,0)==-1);
        }
        for(unsigned j=0;j<DOTR_PRACTICE_BOARD_COUNT;++j)
            check(!__builtin_memcmp(saved[j],modelSlots[dotr_board_slot_number(j)],sizeof saved[j]));
    }
    check(frees==initial_frees && deleted==initial_deleted);
}
static void board_bookings(void) {
    const int leaders[2] = {1,100};
    const dotr_model_node_sphere_t root = {.center={1,2,3},.radius=45};
    dotr_board_slot_t board[DOTR_PRACTICE_BOARD_COUNT] = {0};
    check(dotr_szmodel_publish_board(board)==-ESTALE);
    merge_test=1;
    check(!dotr_szmodel_prepare_practice_groups(leaders));
    check(dotr_szmodel_prepare_practice_groups(leaders)==-EBUSY);
    for(unsigned i=0;i<DOTR_PRACTICE_BOARD_COUNT;++i) {
        const unsigned id=dotr_board_slot_number(i);
        check(!SzModel_IsModelReady(id) && !SzModel_IsModelStandby(id));
        SzModel_SetDrawFlag(id,1);
        board[i].root=&root;
        board[i].nodes=id==83?4:id>=2 && id<=4?2:1;
        if(board[i].nodes>1) board[i].frames[0]=id==2?1001:201;
    }
    board[16].root=NULL;
    check(dotr_szmodel_publish_board(board)==-EBADMSG);
    check(!SzModel_IsModelStandby(0) && !SzModel_IsModelDisp(2));
    board[16].root=&root;
    check(!dotr_szmodel_publish_board(board));
    check(dotr_szmodel_publish_board(board)==-ESTALE);
    for(unsigned i=0;i<DOTR_PRACTICE_BOARD_COUNT;++i) {
        const unsigned id=dotr_board_slot_number(i);
        check(SzModel_IsModelStandby(id) && SzModel_IsModelDisp(id));
        check(SzModel_GetRefNum(id)==board[i].nodes && SzModel_GetRadius(id)==45);
        check(SzModel_SetAnimDirect(id,0)==(board[i].frames[0]!=0));
    }
    dotr_szmodel_advance_all();
    float frame;
    __builtin_memcpy(&frame,&modelSlots[2]->slots[9],4);
    check(frame==3.0f);
    battle_bookings();
    dotr_szmodel_retire_board();
    dotr_szmodel_retire_practice_groups();
    for(unsigned i=0;i<DOTR_PRACTICE_BOARD_COUNT;++i) {
        const unsigned id=dotr_board_slot_number(i);
        check(!SzModel_IsModelStandby(id) && !SzModel_IsModelDisp(id));
        check(SzModel_GetModelNo(id)==999 && !SzModel_SetAnimDirect(id,0));
    }
    check(dotr_szmodel_prepare_practice_groups(NULL)==-EINVAL);
    check(!dotr_szmodel_prepare_editor_groups());
    check(dotr_szmodel_prepare_practice_groups(leaders)==-EBUSY);
    check(dotr_szmodel_publish_board(board)==-ESTALE);
    board[5]=(dotr_board_slot_t){0};
    check(dotr_szmodel_publish_board(board)==-ESTALE);
    board[6]=(dotr_board_slot_t){0};
    check(!dotr_szmodel_publish_board(board));
    for(unsigned i=0;i<DOTR_PRACTICE_BOARD_COUNT;++i) {
        const unsigned id=dotr_board_slot_number(i);
        check(!!SzModel_IsModelStandby(id)==(id!=5 && id!=6));
    }
    dotr_szmodel_retire_practice_groups();
    check(!dotr_szmodel_prepare_practice_groups(leaders));
    check(dotr_szmodel_publish_board(board)==-EBADMSG);
    check(!SzModel_IsModelStandby(0));
    dotr_szmodel_retire_practice_groups();
    merge_test=0;
}
#endif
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
static void make_member(u32 *h) {
    __builtin_memset(h, 0, 192);
    h[0]=0x304852; h[2]=h[3]=192;
    h[4]=112; h[5]=64; h[20]=176; h[21]=16;
    h[44]=0xffffffffu;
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
        make_member((u32 *)(merge_data+(i?14016:0)));
        modelSlots[34+i]=(void *)obj[i];
        *(s32 *)(obj[i]+0x1ec)=-1;
        obj[i][0x20c]=9; /* Pending, prior ownership bit set. */
    }
    req[3]=0x80000000u; req[2]=req[4]=28672; req[5]=(u32)merge_data; req[7]=36;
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
    {
        __builtin_memset(modelSlots,0xff,84*4);
        __builtin_memset(motionBlurs,0xa5,32*0x70);
        motionBlurMode=9;
        check(SzModel_Init()==1 && !motionBlurMode);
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
    u32 r[9]={0}; r[3]=0x80000000; r[2]=r[4]=192;
    u32 *h=(u32 *)SzMem_Alloc(0x210); check(h!=NULL);
    if(!h) return 1;
    r[5]=(u32)h; make_member(h);
    check(dotr_model_accept_pack(r,1,1) && r[5]==(u32)h);
    check(!dotr_model_accept_pack(r,0,1) && r[5]==(u32)h);
    r[3]=0;h[0]=0;
    check(!dotr_model_accept_pack(r,1,1) && r[5]==(u32)h);
    h[0]=0x304852;r[4]=191;
    check(!dotr_model_accept_pack(r,1,1) && r[5]==(u32)h);
    r[3]=0x80000000;r[4]=192;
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
    }
#if !defined(DOTR_MODEL_RETAIL) && !defined(DOTR_MODEL_DISC)
    viewer_bookings();
    board_bookings();
    map_bookings();
#endif
    for(int i=0;i<84;i++)
        check(SzModel_Destroy(i)==1 && !modelSlots[i] && !SzModel_Destroy(i));
#ifdef DOTR_MODEL_DISC
    printf("DOTR model-startup %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
#endif
    return dotr_model_result();
}
