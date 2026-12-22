/* Cold retail duel (stage zero) and battle initialization. Game mode and
 * the light binding are observed at their caller boundary; no game scene. */
#include "common.h"
#include "dreamcast/duel_card_draw.h"
extern s32 battleState[];
extern u16 D_00318118;
extern u8 gSzDuel_MapData[][7][7],gSzDuel_CardConstInfo[],D_002C9DF0[],D_002CC5F0[];
static unsigned cases,failures,lights,modes,reads,option;
static void check(int ok) { cases++; failures+=!ok; }
extern int dotr_duel_controller_ready(const DuelPlayer *);
#ifndef DOTR_DUEL_DISC
static unsigned diagnostics;
int __wrap_printf(const char *fmt, ...) {
    __builtin_va_list args;
    __builtin_va_start(args,fmt);
    unsigned id=__builtin_va_arg(args,unsigned);
    unsigned size=__builtin_va_arg(args,unsigned);
    __builtin_va_end(args);
    check(!__builtin_strcmp(fmt,"DotR: unsupported external duel controller %u (%u bytes)\n")
          && id==36 && size==48);
    ++diagnostics;
    return 0;
}
#endif
/* Capture the camera arguments, not rendered pixels. Unexpected camera calls
 * during ordinary startup are still failures. The map and model setters run. */
static unsigned map_camera;
static s32 capture_camera(s32 view,const void *src,unsigned which) {
    static const u32 expected[2][4]={{0,0,0,0},{0x44480000,0x3fc90fdb,0x3fc90a22,0}};
    check(map_camera==1+which && view==0 && src &&
          !__builtin_memcmp(src,expected[which],16));
    ++map_camera;
    return 1;
}
s32 SzView_SetCP(s32 view,void *src) { return capture_camera(view,src,0); }
s32 SzView_SetLookSP(s32 view,f32 *src) { return capture_camera(view,src,1); }
static void map_edit(int custom) {
    static _Alignas(16) u8 slots[84][0x210];
    check((u32)&D_00318118==(u32)duelState.b+0xc88);
    for(int i=0;i<84;i++) modelSlots[i]=(void *)slots[i];
    __builtin_memset(slots,0xa7,sizeof slots);
    for(int i=0;i<84;i++) if(i<5 || i>=74) slots[i][0x20c]=0xa5;
    __builtin_memset(boardSquares,0xa5,sizeof(boardSquares));
    __builtin_memset(dotr_custom_duel,0xa5,sizeof(dotr_custom_duel));
    map_camera=1;
    SzDuel_InitMapEdit(custom);
    check(map_camera==3);
    map_camera=0;
    for(int i=0;i<84;i++) {
        check(slots[i][0x20c]==(0xa5 | (i<5 || i>=74 ? 2:0)));
        modelSlots[i]=0;
    }
    for(int z=0;z<7;z++) for(int x=0;x<7;x++) {
        MapInfo *cell=&boardSquares[z][x];
        static const u8 zero[4]={0};
        check(!cell->TargetSelectionHighlight && !__builtin_memcmp(&cell->Highlight,zero,4) &&
              !__builtin_memcmp(&cell->BorderOutline,zero,4) &&
              !__builtin_memcmp(&cell->TargetHighlight,zero,4) &&
              !__builtin_memcmp(&cell->TargetBorderOutline,zero,4));
    }
    check(dotr_custom_duel[0x8f]==3 && dotr_custom_duel[0x90]==3 &&
          !dotr_custom_duel[0x91] && dotr_custom_duel[0x92]==0xa4);
    check(dotr_custom_duel[0x8c]==(custom?3:0xa5) && dotr_custom_duel[0x8d]==(custom?5:0xa5));
    check(duelState.b[0xd57]==0x63 && !duelState.b[0xd63]);
}
int unexpected(void) { failures++; return 0; }
s64 SzGame_GetMode(s32 n) { modes++; check(n==1);return 0; }
s32 SzView_SetStraightLight(s32 n,s32 set,s32 v) {
    lights++;check(!n && set==9 && v==1);return 1;
}
s32 SzData_GetOption(s32 side,s32 index) { reads++;check(!side&&index==1);return option; }
__attribute__((noinline)) int duel_result(void) {return failures!=0;}
#ifdef DOTR_DUEL_DISC
extern int printf(const char *,...);
#endif
int main(void) {
    __builtin_memset(&duelState,0xa5,sizeof(duelState));
    __builtin_memset(duelUnits,0xa5,sizeof(duelUnits));
    __builtin_memset(boardSquares,0xa5,sizeof(boardSquares));
    __builtin_memset(cardControls,0xa5,6*160);
    __builtin_memset(cardRequests,0xa5,32*160);
    __builtin_memset(battleState,0xa5,12);
    SzDuel_Initialize();SzBattle_Initialize();
    check(lights==1 && modes==1);
    check(battleState[0]==-1 && battleState[1]==-1 && !battleState[2]);
    check(duelState.b[0xd34]==0x80 && !duelState.b[0xd37] && duelState.b[0xd50]==2);
    for(int i=0;i<32;i++) {
        CardRequest *r=(void *)(cardRequests+i*160);
        /* Geometry is clipped in two aligned native banks, not EE scratch. */
        const CardRequest *first=(const void *)cardRequests;
        check(r->nodePtr && !((u32)r->nodePtr & 15) &&
              (u32)r->work-(u32)r->nodePtr==DOTR_CARD_CORNERS*sizeof(dotr_card_vertex_t) &&
              (r->flags & 0xfff)==DOTR_CARD_CORNERS && !r->unit &&
              r->nodePtr==first->nodePtr && r->work==first->work);
    }
    for(int i=0;i<6;i++) { u8 *r=cardControls+160*i;
        check(!*(s32 *)r && !*(u32 *)(r+0x98) && *(u32 *)(r+0x9c)==255);
    }
    for(int z=0;z<7;z++)for(int x=0;x<7;x++) {
        MapInfo *m=&boardSquares[z][x];
        check(m->field==7 && !m->unit && m->mapAlpha==128 && !m->MapMovable && !m->fieldRate);
    }
    SzDuel_SetupMap(1);
    for(int z=0;z<7;z++)for(int x=0;x<7;x++)check(boardSquares[z][x].field==gSzDuel_MapData[1][z][x]);
    for(int s=0;s<3;s++)for(int i=0;i<11;i++) {
        Unit *u=&duelUnits[s][i];
        check(u->cardNo==999 && !u->constInfo && !u->cardModel && u->modelId==84 &&
              u->locCol==7 && u->locRow==7);
    }
    for(int s=0;s<2;s++) {
        DuelPlayer *p=DUEL_PLAYER(s);
        check(!p->loadedData && !p->loadedSize);
        check(*(s16 *)((u8 *)p+0x33a)==4000 && p->taskList[0].ownerId==s*256);
        check(!p->deck.count && !p->grave.count && !p->hand.count);
        for(int i=0;i<40;i++) check(p->deck.cards[i]==999);
        for(int i=0;i<120;i++) check(p->grave.cards[i]==999);
        for(int i=0;i<5;i++) check(p->hand.cards[i]==999);
    }
    for(int i=0;i<854;i++) {
        Unit u;__builtin_memset(&u,0xa5,sizeof u);
        SzDuel_InitCardInfo(&u,i);
        const CardConstInfo *r=(const void *)(gSzDuel_CardConstInfo+20*i);
        check(i==0x29f ? (!u.constInfo && u.cardNo==999) :
              (u.constInfo==r && u.cardNo==i && u.kind==r->kind && u.attr==(r->lvAttr&15)));
        if(i!=0x29f && r->effectId!=65535) {
            int bytes=i<683?40:8;
            check(!__builtin_memcmp(&u.cardEffects,(i<683?D_002C9DF0:D_002CC5F0)+r->effectId*bytes,bytes));
        }
    }
    option=0;check(SzDuel_GetOption3DBattle()==0);
    option=1;check(SzDuel_GetOption3DBattle()==1 && reads==2);
    map_edit(0); map_edit(1);
    DuelPlayer *p=DUEL_PLAYER(1);
    for (unsigned i=0;i<37;i++) {
        p->duelistId=i;
        check(dotr_duel_controller_ready(p));
    }
    p->loadedData=1; /* impossible address: the native guard must not read it */
    p->loadedSize=48;
    check(!dotr_duel_controller_ready(p));
    p->duelistId=100; check(dotr_duel_controller_ready(p));
    p->duelistId=101; check(dotr_duel_controller_ready(p));
#ifndef DOTR_DUEL_DISC
    check(diagnostics==1);
#endif
#ifdef DOTR_DUEL_DISC
    printf("DOTR duel-startup %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
#endif
    return duel_result();
}
