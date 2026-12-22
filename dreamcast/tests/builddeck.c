/* Real deck setup, sort, ghost and profile code. Expected card order comes
   independently from the original ELF and the saved fixture's insertion order. */
#include "common.h"
#include "deck_oracle.h"
#include "dreamcast/deck_frame.h"
#ifdef DECK_DRAW_CHECK
void check_deck_packets(const dotr_deck_frame_t *frame, void (*check)(int));
#endif
#ifdef DECK_CONTENT_CHECK
#include "dreamcast/pad.h"
#include "dreamcast/maple_controls.h"
#include "dreamcast/trade_frame.h"
#include "dreamcast/gallery_selection.h"
static unsigned buttons[2]={DOTR_KEY_START|DOTR_KEY_UP,0};
static int pending_files, since_reincarnation=5;
s32 SzFile_InqRequestEx(void) { return pending_files; }
s32 Taku_Get_Duel5_flg(void) { return since_reincarnation; }
int start_gallery_flights(void) {
    for(int i=0;i<8;++i)
        if(!lSzDuel_ReqGhostCard(300+i,i%5,i&1,(i>>1)&1,0)) return 0;
    return 1;
}

unsigned flight_time(void) {
    return duelState.s.pick->pad00[2];
}
int dotr_pad_sample(int port, struct dotr_pad_sample *out) {
    if((unsigned)port>=2) return 0;
    *out=(struct dotr_pad_sample){buttons[port],{128,128,128,128},0};
    return 1;
}
void check_trade_packets(const dotr_trade_prompts_t *f, void (*check)(int));
void check_trade_details(void (*check)(int));
void check_map_packets(int mode, unsigned selection, void (*check)(int));
void check_custom_packets(void (*check)(int));
void check_deck_layers(unsigned mode,unsigned page,void (*check)(int));
void check_deck_catalogue(const dotr_deck_frame_t *frame, unsigned first, void (*check)(int));
#endif

static volatile unsigned cases, failures, first_bad;
s32 SzGame_GetFrameCount(void) { return 10; }
static void expect(int ok);
s32 SzGame_GetMenuNum(s32 item) { (void)item; expect(0); return 0; }
static void expect(int ok) {
    ++cases;
    if (!ok) { if (!failures) first_bad = cases; ++failures; }
}
/* Unrelated sound option 2 shares SzData_SetOption with language option 0.
   This fixture must never invoke it; it is not a sound provider. */
s32 __wrap_SzSound_SetOutput(s32 stereo) { (void)stereo; expect(0); return 0; }

static void list(const u16 *actual, const u16 *expected, int count, int capacity) {
    for (int i=0; i<capacity; ++i) expect(actual[i] == (i<count ? expected[i] : 999));
}

static void check_frame(u8 *ghosts) {
    DuelState *d=&duelState.s;
    dotr_deck_frame_t frame={.depth=97};
    d->mode=3;
    d->scroll=0;
    ghosts[30]=129;
    expect(dotr_deck_capture(&frame,true)<0 && frame.depth==97);
    for(int i=0;i<7;++i) expect(ghosts[4*i+2]==128);
    ghosts[30]=128;
    for(int progress=128;progress>0;progress-=16) {
        expect(dotr_deck_capture(&frame,true)==0);
        expect(frame.ghost_count==8 && frame.depth==0xfffff8);
        expect(frame.deck==2 && frame.player==1 && frame.deck_cost==fixture_cost);
        expect(frame.columns[0].secondary && !frame.columns[1].secondary);
#ifdef DECK_DRAW_CHECK
        if(progress==128)
            check_deck_packets(&frame,expect);
#endif
        for(int i=0;i<8;++i) {
            const dotr_deck_ghost_t *g=&frame.ghosts[i];
            expect(g->card.card==300+i && g->card.leader==!!(i&2));
            expect(g->x==((i&1)?328:8)+progress*((i&1)?-320:320)/128);
            expect(g->y==112+54*(8+i) && g->opacity==((i&4)?128-progress:progress));
            expect(ghosts[4*i+2]==progress-16);
        }
    }
    static const int slides[]={-320,-319,0,319,320,321,640};
    d->mode=4;
    for(int i=0;i<7;++i) {
        d->scroll=slides[i];
        expect(!dotr_deck_capture(&frame,true) && !frame.ghost_count);
        expect(frame.library==(i>=5));
        expect(frame.detail_card==(i<2 ? d->deckList[d->deckRow] :
                                   i>2 ? d->trunkList[20+d->trunkRow] : -1));
        for(int side=0;side<2;++side) {
            const dotr_deck_column_t *col=&frame.columns[side];
            expect(col->visible==(side ? i<4 : i>0 && i<6));
            if(!col->visible) continue;
            expect(col->secondary==side && col->x==slides[i]+8+320*side);
            for(int row=0;row<5;++row) {
                const dotr_deck_card_t *card=&col->cards[row];
                int id=side ? d->deckList[row] : d->trunkList[20+row];
                expect(card->card==id && card->leader==(side && !row));
                expect(card->dim==(!side && SzData_GetBagCount(1,id,3)==0));
                if(card->leader) expect(card->color==6);
                else expect(card->total==SzData_GetBagCount(1,id,-1));
            }
        }
    }
    d->scroll=0;
    d->deckTop=1;
    expect(!dotr_deck_capture(&frame,false) && !frame.columns[1].cards[0].leader);
    d->deckTop=37;
    expect(dotr_deck_capture(&frame,false)<0);
    d->deckTop=0;
}

__attribute__((noinline)) int builddeck_result(void) { return failures != 0; }
int main(void) {
    for (int language=0; language<2; ++language) {
        const int side = 1, selected = 2;
        unsigned char *scratch = dotr_campaign_work;
        const int extra[] = {42,77,96,501};
        SzData_SetRoseFlag(language);
        SzData_ClearData(0);
        SzData_ClearData(1);
        expect(SzData_SetOption(0,0,language));
        expect(SzData_SetOption(1,0,!language));  /* language source is profile of side 0 */
        expect(SzData_SetCurrentDeck(side,selected));
        expect(SzData_AddBag2(side,17,5000,853));
        expect(SzData_PushDeckLeader(side,selected,853));
        for (int i=0;i<40;++i) {
            int card=4+37*(i%20);
            expect(SzData_AddBag2(side,17,8000+i,card));
            expect(SzData_PushDeck(side,selected,card));
        }
        for (int i=0;i<4;++i) expect(SzData_AddBag2(side,17,1000+i,extra[i]));
        __builtin_memset(scratch,0xa5,0x720);
        SzDuel_InitBuildDeck(side);
        const u16 *bag=(u16 *)scratch, *deck=(u16 *)(scratch+0x6ac);
        expect(duelState.s.trunkList==bag && duelState.s.deckList==deck);
        expect(*(u8 **)(duelState.b+0x6d0)==scratch+0x6fe);
        expect(*(u8 **)(duelState.b+0x6d4)==(language ? gSzDuel_NameIndex1 : gSzDuel_NameIndex0));
        expect(duelState.s.trunkCount==25 && duelState.s.deckCount==41);
        expect(duelState.s.player==side && duelState.s.depth==0xfffff8);
        expect(SzData_GetDeckCost(side,selected)==fixture_cost);
        expect(deck[0]==853 && deck[1]!=853);
        list(bag,initial_bag,25,854);
        list(deck+1,initial_deck,40,40);

        /* Deliberately repeat the first key. The final number key must
           still run on equal class or AP; neither sort may move the leader. */
        u8 *keys=duelState.b+0xcb6;
        keys[0]=keys[1]=4; keys[2]=10;
        keys[3]=keys[4]=2; keys[5]=10;
        lSzDuel_SortBag(); lSzDuel_SortDeck();
        list(bag,class_bag,25,854);
        list(deck+1,ap_deck,40,40);
        expect(deck[0]==853);

        keys[0]=keys[1]=keys[3]=keys[4]=1;
        lSzDuel_SortBag(); lSzDuel_SortDeck();
        list(bag,name_bag[language],25,854);
        list(deck+1,name_deck[language],40,40);
        expect(deck[0]==853);
        /* Rebuild adds one new trunk entry and removes a different one.
           It must clamp the five-row scroll window without changing the deck. */
        expect(SzData_ClearCardInfo(SzData_GetCardInfo(side,77,0)));
        expect(SzData_AddBag2(side,17,4000,311));
        duelState.s.trunkTop = 127;
        lSzDuel_ReBuildBag();
        expect(duelState.s.trunkTop == 20 && duelState.s.trunkCount == 25);
        list(bag,rebuilt[language],25,854);
        list(deck+1,name_deck[language],40,40);

        /* Init clears only each ghost's state byte. Allocate all eight
           with distinct bit patterns, then ensure a ninth changes nothing. */
        for (int i=0;i<8;++i) {
            u8 *p=scratch + 0x6fe + i*4;
            expect(p[0]==0xa5 && p[1]==0xa5 && p[2]==0 && p[3]==0xa5);
            expect(lSzDuel_ReqGhostCard(300+i,8+i,i&1,(i>>1)&1,(i>>2)&1)==1);
        }
        expect(lSzDuel_ReqGhostCard(450,31,1,1,1)==0);
        for (int i=0;i<8;++i) {
            u8 *p=scratch + 0x6fe + i*4;
            expect(*(u16 *)p == 300+i && p[2]==0x80 && p[3]==(8+i+(i<<5)));
        }
        check_frame(scratch+0x6fe);
        expect(scratch[0x71e]==0xa5 && scratch[0x71f]==0xa5 && deck[0]==853);
        expect(SzData_GetLeader(side,selected)==853);
        for (int i=0;i<40;++i) expect(SzData_GetCardNo(side,selected,i)==4+37*(i%20));
#ifdef DECK_CONTENT_CHECK
        if(!language) {
            dotr_deck_frame_t frame;
            duelState.s.trunkTop=0;
            duelState.s.trunkCount=854;
            duelState.s.trunkList[0]=42;
            duelState.s.trunkRow=0;
            duelState.s.mode=3;
            duelState.s.wave2=0x5800;
            expect(!dotr_deck_capture_live(&frame) && frame.can_reincarnate &&
                   frame.pulse==88 && frame.portrait_row==853 && frame.bag_total==4);
            pending_files=1;
            expect(!dotr_deck_capture_live(&frame) && !frame.can_reincarnate);
            pending_files=0;
            since_reincarnation=4;
            expect(!dotr_deck_capture_live(&frame) && !frame.can_reincarnate);
            since_reincarnation=5;
            duelState.s.mode=4;
            SzPad_Init();
            SzPad_Status();
            dotr_pad_select_context(0,dotr_gallery_context(6,0,duelState.s.mode));
            SzPad_VSync();
            SzPad_Act();
            expect(!dotr_deck_capture_live(&frame) && frame.shortcuts && frame.columns[1].secondary);
            SzPad_Term();
            for(unsigned first=0;first<854;first+=5) {
                for(unsigned j=0;j<5;++j)
                    duelState.s.trunkList[j]=first+j<854 ? first+j : 999;
                expect(!dotr_deck_capture(&frame,false));
                check_deck_catalogue(&frame,first,expect);
            }
            expect(SzData_AddBag2(side,17,4001,42));
            lSzDuel_ReBuildBag();
            expect(!dotr_deck_capture(&frame,false) && frame.bag_total==5);
            DuelState *s=&duelState.s;
            s->trunkTop=s->trunkRow=s->deckTop=s->deckRow=0;
            s->trunkList[0]=42;
            s->deckList[0]=42;
            for(unsigned page=0;page<4;++page) {
                s->sort3=s->sort4=page;
                s->scroll=320;
                s->mode=1;
                check_deck_layers(1,page,expect);
                s->scroll=-320;
                s->mode=6;
                check_deck_layers(6,page,expect);
            }
            s->sort3=0;
            s->scroll=640;
            s->mode=0;
            s->digit[0]=76;
            s->digit[1]=s->digit[2]=9;
            check_deck_layers(0,0,expect);
            s->scroll=320;
            for(unsigned i=0;i<3;++i) s->pick->ids[i]=50+i;
            for(unsigned i=0;i<8;++i) s->code[i]="az09w3hj"[i];
            for(unsigned mode=7;mode<=13;++mode) {
                s->mode=mode;
                s->sel=mode==8 ? 79 : mode==9 ? 7 : 1;
                s->step=2;
                check_deck_layers(mode,0,expect);
            }
        }
#endif
    }
#ifdef DECK_CONTENT_CHECK
    DuelState *d=&duelState.s;
    static u16 lists[2][854];
    static u8 offers[2][854];
    u8 *picked[2]={offers[0],offers[1]};
    __builtin_memcpy(duelState.b+0x6e0,picked,sizeof(picked));
    lists[0][853]=37;
    lists[1][853]=71;
    offers[1][71]=2;
    d->scroll=d->scrollTo=0;
    d->trunkList=lists[0];
    d->deckList=lists[1];
    d->trunkCount=d->deckCount=854;
    d->trunkRow=d->deckRow=4;
    d->trunkTop=d->deckTop=849;
    d->idleTimer=d->unkC98=0;
    d->pstate[0]=d->pstate[1]=1;
    d->pstate[2]=0;
    d->pstate[3]=1;
    SzPad_Init();
    SzPad_Status();
    dotr_pad_select_context(0,DOTR_PAD_TRADE);
    dotr_pad_select_context(1,DOTR_PAD_TRADE);
    buttons[0]=0;
    buttons[1]=DOTR_KEY_START;
    for(int i=0;i<12;++i) { SzPad_VSync(); SzPad_Act(); }
    dotr_trade_prompts_t f;
    expect(!dotr_trade_prompts_capture(&f) && !f.ports[0].shortcuts && f.ports[1].shortcuts);
    SzPad_Term();
    check_trade_packets(&f,expect);
    /* Both slots point at the same base card; the two saves have unlocked
       different variants. The display must not change the deck editor. */
    dotr_native_picture_t panes[2];
    int base=SzDuel_Xax2New(81);
    lists[0][853]=lists[1][853]=base;
    d->scroll=d->scrollTo=320;
    for(unsigned reverse=0;reverse<2;++reverse) {
        SzData_SetRoseFlag(reverse);
        d->player=reverse;
        d->sort3=d->sort4=0;
        ((u8 *)SzData_GetData(0))[0xfe90+9]=1;
        ((u8 *)SzData_GetData(1))[0xfe90+9]=2;
        expect(dotr_native_trade_detail_pictures(panes)==3);
        expect(panes[0].row==863 && panes[1].row==864 && d->player==reverse);
        expect(panes[0].left==157 && panes[1].left==477);
        check_trade_details(expect);
        d->sort3=1;
        expect(dotr_native_trade_detail_pictures(panes)==2);
        ((u8 *)SzData_GetData(1))[0xfe90+9]=255;
        expect(dotr_native_trade_detail_pictures(panes)==2 && panes[1].row==base);
        d->sort3=0;
        expect(dotr_native_basic_detail_picture(base,0,0,panes) &&
               panes[0].row==(reverse ? base : 863));
    }
    d->pstate[0]=4;
    d->unkC98=10;
    d->pstate[3]=2;
    lists[1][853]=999;
    expect(!dotr_trade_prompts_capture(&f) && !f.ports[0].list && f.ports[0].cursor &&
           !f.ports[0].show_hints && f.ports[1].cursor && !f.ports[1].has_card &&
           !f.ports[1].show_hints && !f.ports[1].shortcuts && f.ports[1].group==2);
    d->deckTop=850;
    expect(dotr_trade_prompts_capture(&f)<0 && f.ports[1].group==2);
    u8 *work=dotr_custom_duel;
    __builtin_memset(work,0,0xa0);
    for(int i=0;i<2;++i) {
        work[0x88]=i;
        for(int m=0;m<8;++m) {
            work[2]=m<5 ? 0x10+m : m==5 ? 0x20 : m==6 ? 0x30 : 0;
            work[3]=m==6 ? 0x30 : m==5 ? 0 : work[2];
            check_custom_packets(expect);
        }
    }
    work[0x88]=work[3]=0;
    work[2]=0x40;
    work[0x8a]=34;
    for(unsigned i=0;i<34;++i) {
        unsigned owner=i<24 ? 2 : (i-24)/5, id=i<24 ? i : (i-24)%5;
        u16 key=(owner<<8)|id;
        __builtin_memcpy(work+0x18+2*i,&key,2);
        if(owner<2) __builtin_memset((u8*)SzData_GetData(owner)+0xfea3+49*id,i-24,49);
    }
    for(unsigned i=0;i<34;++i) {
        work[0x89]=(i+32)%34;
        check_map_packets(9,i,expect);
    }
    work[2]=0x17;
    work[0x88]=1;
    work[0x8d]=5;
    for(unsigned i=0;i<5;++i) {
        work[0x8c]=(i+3)%5;
        check_map_packets(9,i+34,expect);
    }
    for(unsigned i=0;i<49;++i) boardSquares[i/7][i%7].field=i%10;
    for(unsigned i=0;i<10;++i) {
        work[0x8f]=i%7;
        work[0x90]=i/7;
        d->wave2=i*0xc00;
        check_map_packets(13,i,expect);
    }
#endif
    return builddeck_result();
}
