/* The real mode Init/Act/Draw/Term and fever award, using the production
 * tables/workspace. Controllers, GS texture/packet services, popup and sound
 * are the measurement boundaries, not hardware or a rendered-frame claim. */
#include "common.h"
#include "dreamcast/slot_frame.h"
#include <errno.h>
#include "fever_cases.h"
static volatile u32 trace=2166136261u;
extern u8 slotReels[], slotFlares[], slotFlash[], gSh_DlgInfo, CanStillGet3InARow;
extern void *slotReelCards;
extern u8 DeveloperMode, nextSlotDropNumber, VisualDelayTimer;
extern u16 nextSlotDrop;
static volatile u32 checks, failures, first_bad, frames, packets;
static u32 buttons, starts, stops, brakes, pops, opened, closed, ready, assigned, pictures;
static int cursor, result_kind[8], result_card[8];
static u64 texture[10];
static int item;
static void expect(int ok) {
    ++checks; if (!ok) { if (!failures) first_bad=checks; ++failures; }
}
static u8 *reel(int i) { return slotReels+i*0x3a; }
s32 SzSound_PlaySE(s32 c,s32 se) {
    expect(!c);
    if (se==0x1e) ++starts; else if(se==0x21) ++brakes;
    else expect(se==0x20 || se==7 || se==25);
    return 0;
}
s32 SzSound_StopSE(s32 c,s32 se) { ++stops; expect(!c && se==0x1e); return 0; }
s32 SzPad_Check(s32 c,s32 m,s32 keys) { expect(!c && !m); return buttons & keys; }
s32 SzPad_IsAnalog(s32 c) { expect(!c); return 0; }
u8 SzPad_GetAnalogInfo(s32 c,s32 n) { (void)c;(void)n; expect(0);return 0; }
void SzGame_Pop(void) { ++pops; }
void SzDuel_OpenMsgPopup(s32 kind,s32 x,s32 y,s32 id) {
    expect(!x && !y && opened<8);
    if (opened<8) { result_kind[opened]=kind; result_card[opened]=id; }
    ++opened;
}
void SzDuel_CloseMsgPopup(void) { ++closed; }
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
s32 RhBase_GetVifPacketArea(void) { ++frames; cursor=0x20000; return cursor; }
void RhBase_SetVifPacketArea(s32 p) { expect(p==cursor); }
s32 RhBase_GetUserGsAddress(void) { return 16; }
s32 SzText_LoadRequest(s32 k,s32 n) { expect((k==9 && (n==0 || n==1)) || (k==3 && n==7)); return (s32)&texture; }
u16 SzText_InitClutManage(s16 a,s32 n) { expect(a==16 && n==1); return 2; }
s32 SzText_DoRequest_Pipe(s32 p,s32 k,s32 a,s32 *n) {
    expect(p==cursor && (k==3||k==9) && a==18 && !n); return cursor+=16;
}
s32 RhText_SetTextureFlush(s32 p) { expect(p==cursor); return cursor+=16; }
s32 SzText_FreeRequest(s32 k,s32 n) { expect((k==3||k==9) && n==-1);return 0; }
void *SzText_GetReadyItem(s32 k,s32 id) {
    ++ready; expect(k==1 && id==60); item=(s32)&texture; return &item;
}
s32 SzText_Load_Pipe(s32 p,s32 t,s32 a,s32 size) {
    expect(p==cursor && t==(s32)&texture && a>=18 && a<=24 && size);
    *(s32 *)size=2; return cursor+=16;
}
s32 __wrap_ExSortPrim_Pipe(s32 p,s32 primitive,s32 ot,s32 z) {
    ++packets; expect(p==cursor && primitive && !ot && (z==-1||z==0));
    u16 *header=(void *)primitive;
    u64 *regs=(u64 *)(primitive+16)+header[0];
    if (header[1]&0x200)
        expect(regs[0]==0x44 || regs[0]==0x48 || regs[0]==0x49 || regs[0]==0x8000000042ULL);
    else {
        /* The four card pictures per reel carry a clamp, no alpha write. */
        ++pictures;
        expect((header[1]&0x4020)==0x4020 && (regs[3]&0xffffff)==0x20000a);
    }
    if (header[1]&0x20) {
        ++assigned;
        /* The actual ExAssignTexture copies both GS words at +0x30/+0x40,
         * then replaces TCC and TFX in the second word. */
        expect(regs[1]==texture[6] && (regs[2]&~0x1e0ULL)==(texture[8]&~0x1e0ULL));
    }
    return cursor+=16;
}

#endif

static void mix(unsigned v) { trace=(trace^v)*16777619u; }
static void draw(void) {
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
    ShSlot_Draw();
#else
    dotr_slot_frame_t f;
    expect(dotr_slot_capture(&f)==0);
    expect(f.tick==frames && f.state==slotReels[0] && f.available==3);
    if(f.state==3 && gSh_DlgInfo==2 && nextSlotDrop!=0xffff)
        expect(f.reward==nextSlotDrop && f.dialog==(nextSlotDropNumber>3 ? 13 : 12));
    else expect(!f.dialog);
    ++frames;
    for (int r=0;r<3;r++) {
        expect(f.reels[r].spinning==(reel(r)[10]!=4));
        expect(f.reels[r].angle==*(u16 *)(reel(r)+20));
        for (int j=0;j<4;j++) {
            const dotr_slot_card_t *c=&f.reels[r].cards[j];
            expect(c->card==60);
            if (c->height) expect(c->y>=48 && c->y+c->height<=400 &&
                                 c->top<c->bottom && c->bottom<=128);
        }
        if (f.flares[r].divisions) {
            expect(f.flares[r].divisions==9 && f.flares[r].foreground &&
                   f.flares[r].x==206+112*r && f.flares[r].y==425);
            expect(f.flares[r].radius==*(float *)(slotFlares+48*r+16));
        }
    }
    if(f.flashing) {
        for(int i=0;i<5;i++) expect(f.lines[i]-(f.lines[i]>1)==slotFlash[4+i]);
        for(int i=0;i<9;i++) {
            int v=f.cells[i/3][i%3];
            expect(v-(v>1)==slotFlash[9+i]);
        }
    }
#endif
    /* Compare every tick, including stop timing, lamp decay and award order. */
    for(unsigned i=0;i<3*0x3a;i++) mix(slotReels[i]);
    for(unsigned i=0;i<18;i++) mix(slotFlash[i]);
    for(int i=0;i<3;i++) {
        mix(slotFlares[48*i]);
        mix(*(u32 *)(slotFlares+48*i+16));
    }
    mix(gSh_DlgInfo); mix(nextSlotDropNumber); mix(nextSlotDrop); mix(VisualDelayTimer);
    mix(starts); mix(stops); mix(brakes); mix(opened); mix(closed);
}

static void play(void) {
    u8 *d=dotr_campaign_work;
    d[0]=8; d[1]=1; /* distinct direct reels, same symbol to prove duplicate handling */
    for(int r=0;r<3;r++) for(int j=0;j<8;j++) ((u16 *)(d+8))[r*21+j]=60;
    for(int j=0;j<5;j++) ((u16 *)(d+0x86))[j]=j==1?400:0xffff;
    ShSlot_Init(0);
    expect(slotReelCards==d && !DeveloperMode && slotReels[0]==1 && starts==1);
    expect(CanStillGet3InARow==3 && ((u16 *)(d+0x86))[0]==0xfffe);
    for(int j=0;j<3;j++) {
        expect(reel(j)[10]==1 && slotFlares[48*j]==40);
        for (int i=0;i<8;i++) expect(((u16 *)(reel(j)+26))[i]==60);
    }
    for(int tick=0;tick<33;tick++) draw();
    for(int r=0;r<3;r++) expect(reel(r)[10]==2 && *(s16 *)(reel(r)+22)==32);
    buttons=0xb0; ShSlot_Act(); buttons=0;
    for(int r=0;r<3;r++) expect(reel(r)[10]==3 && reel(r)[11]>=5 && slotFlares[48*r]==16);
    expect(brakes==3);
    for(int i=0;i<12 && reel(2)[10]!=4;i++) draw();
    for(int r=0;r<3;r++) expect(reel(r)[10]==4 && *(u16 *)(reel(r)+24)==60);
    ShSlot_Act(); expect(slotReels[0]==2 && stops==1 && CanStillGet3InARow==3);
    for(int i=0;i<45 && slotReels[0]!=3;i++) { ShSlot_Act(); draw(); }
    expect(slotReels[0]==3 && !CanStillGet3InARow && slotFlash[4]==1 && slotFlash[5]==1);
    for(int i=0;i<80 && slotReels[0]!=4;i++) {
        buttons=gSh_DlgInfo==2?0x80:0; ShSlot_Act(); draw();
    }
    expect(opened==3 && result_kind[0]==2 && result_card[0]==60);
    expect(result_kind[1]==3 && result_card[1]==87 && result_kind[2]==3 && result_card[2]==400);
    expect(slotReels[0]==4 && closed==1 && nextSlotDropNumber==8 && nextSlotDrop==0xffff);
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
    expect(packets>0 && assigned>0 && ready==12*frames && pictures==ready);
#else
    expect(!packets && !assigned && !ready && !pictures);
#endif
    buttons=0; ShSlot_Act(); ShSlot_Term(); expect(pops==1);
}
__attribute__((noinline)) int slot_mode_result(void) { return failures!=0; }
static void fever_awards(void) {
    /* Start at the first winning line; the retail +1 symbol offset picks
     * non-special card 7. The real SH-4 RNG and board lookup select the award. */
    slotFlash[4]=1;
    *(s16 *)(reel(0)+0x12)=0;
    ((u16 *)(reel(0)+0x1a))[1]=7;
    expect(SzDuel_GetCardConstInfo(0x29f)==NULL);
    for (unsigned i=0;i<sizeof fever_cases/sizeof fever_cases[0];i++) {
        nextSlotDropNumber=3;
        func_0019A5B0(fever_cases[i][0]);
        ShSlot_HitCardRequest();
        expect(nextSlotDropNumber==4 && nextSlotDrop==fever_cases[i][1]);
        expect((u32)func_0019A5C8()==fever_cases[i][2]); /* exactly one draw */
    }
}
int main(void) {
    texture[6]=0x19043a12c0340193ULL; texture[8]=0x5763d6731010048eULL;
    play();
    /* Developer entry populates test data, waits for Start and can pop. */
    ShSlot_Init(1); expect(DeveloperMode==1 && slotReels[0]==0 && starts==1 && dotr_campaign_work[0]==16);
    expect(((u16 *)(dotr_campaign_work+8))[8]==820);
    buttons=0x4000; ShSlot_Act(); expect(starts==2 && slotReels[0]==1);
    buttons=0x100; ShSlot_Act(); expect(pops==2);
    fever_awards();
#ifndef DOTR_DC_LEGACY_SCREEN_TEST
    dotr_slot_frame_t f={.tick=65535};
    expect(dotr_slot_capture(NULL)==-EINVAL);
    /* Distinct IDs across the wrap; every scroll position, including the
     * invisible fourth picture and the one-pixel sliver at the bottom. */
    ShSlot_Init(1);
    for (int r=0;r<3;r++)
        for (int j=0;j<16;j++) ((u16 *)(reel(r)+26))[j]=100*r+j;
    for (int scroll=0; scroll<112; ++scroll) {
        for(int r=0;r<3;r++) *(s16 *)(reel(r)+18)=15*112+scroll;
        expect(dotr_slot_capture(&f)==0 && f.tick==scroll);
        for (int r=0;r<3;r++) {
            const dotr_slot_card_t *c=f.reels[r].cards;
            for(int j=0;j<4;j++) expect(c[j].card==100*r+((15+j)&15));
            expect(c[0].y==288+scroll && c[0].height==(scroll>16 ? 112-scroll : 96));
            expect(!c[0].top && c[0].bottom==c[0].height*128/96);
            expect(c[1].height==96 && c[2].height==96);
            expect(c[3].height==(scroll<96 ? scroll : 96));
            if(scroll) expect(c[3].bottom==128 && c[3].top==(96-c[3].height)*128/96);
        }
    }
    f.tick=65535;
    dotr_campaign_work[0]=17;
    ShSlot_Init(0);
    expect(!slotReelCards && dotr_slot_capture(&f)==-EINVAL && f.tick==65535);
    dotr_campaign_work[0]=0;
    ShSlot_Init(0);
    expect(!slotReelCards && dotr_slot_capture(&f)==-EINVAL && f.tick==65535);
#endif
    return slot_mode_result();
}
