/* Authored campaign panels and map-to-duel push, with controlled game
 * services. The real map, font labels, windows and sprite tables are linked. */
#include "common.h"
#include "campaign.h"
#include "dreamcast/campaign_map_ui.h"
#include "dreamcast/campaign_map_script.h"
#include "dreamcast/campaign_map_mode.h"
#include <errno.h>

_Alignas(32) u8 dotr_campaign_work[0x10000];
extern u8 save[332] __asm__("_campaignState");
void map_packets_start(void);
int map_packets_quad(const dotr_campaign_ui_quad_t *);
int map_packets_bytes(void);
int map_packets_control(void);
int map_hud_test(void);
int map_present_test(void);
int map_packets_width(int id);
int map_packets_text(const dotr_map_text_t *);
int map_packets_button(unsigned key,int x,int y);
static volatile unsigned checks, failures, first;
static volatile int error;
#define CHECK(x) do { ++checks; if(!(x)) { if(!first) first=__LINE__; ++failures; } } while(0)
static int busy, ready, loads, pose, motion, visible, stage, setups, events, fail;
static int quads, messages, prompts, help, menu[5], pushes, raised, awards;
static int vmu_count, vmu_width, real_width;
static _Alignas(16) f32 original[16], inverse[16];
s32 RhBase_GetScreenSize(s32 *x,s32 *y) { *x=640; *y=448; return 1; }
s32 RhBase_GetScreenCenter(s32 *x,s32 *y) { *x=*y=2048; return 1; }
s32 RhBase_GetZMinMax(s32 *x,s32 *y) { *x=1; *y=0xffffff; return 1; }
f32 RhBase_GetAspectY(s32 *unused) { return 1; }
s32 SzModel_GetCenter(s32 slot,void *out) {
    CHECK(slot==31 && ready && !visible);
    *(Vec4f *)out=(Vec4f){4,17,12,1};
    return fail!=4;
}
static void check_map_camera(void) {
    _Alignas(16) f32 m[16];
    f32 near,far;
    CHECK(!viewStackIndex && RhView_GetClipZ(&near,&far) && near==3 && far==4096);
    RhGeom_GetMatrix(m);
    CHECK(!__builtin_memcmp(m,original,sizeof m));
    CHECK(!__builtin_memcmp(InvertView,inverse,sizeof inverse));
}
bool dotr_campaign_leader_active(void) { return true; }
int dotr_practice_actor_game_status(int i) { CHECK(i==31 && ready); return 0; }
s32 SzModel_IsModelLoading(s32 i) { CHECK(i==31); return busy; }
s32 SzModel_IsModelStandby(s32 i) { CHECK(i==31); return ready; }
s32 SzModel_Preset(s32 i,s32 k,s32 n) { CHECK(i==31 && k==5 && n==71); pose=0; return 1; }
s32 SzModel_SetPos(s32 i,void *p) { CHECK(i==31 && p && !pose); ++pose; return 1; }
s32 SzModel_SetRot(s32 i,void *p) { CHECK(i==31 && p && pose==1); ++pose; return 1; }
s32 SzModel_Load(s32 i,s32 k,s32 n,s32 packed) {
    CHECK(i==31 && k==-1 && n==71 && packed && pose==2);
    ++loads; busy=1; ready=0;
    return 1;
}
s32 SzModel_SetDrawFlag(s32 i,s32 on) { CHECK(i==31 && visible!=on); visible=on; return 1; }
s32 SzModel_Motion(s32 i) { CHECK(i==31 && visible); ++motion; return 1; }
s32 SzData_GetCurrentDeck(s32 side) { CHECK(!side); return 1; }
s32 SzData_GetDeckCost(s32 side,s32 deck) { CHECK(deck==!side); return 700+side; }
s32 SzData_GetLeader(s32 side,s32 deck) { CHECK(deck==!side); return 60+side; }
s64 SzData_GetRank(s32 side,s32 id) { CHECK(id==60+side); return side ? 6 : 2; }
void SzData_SetupFromConstDeck(s32 side,s32 deck) { CHECK(side==1 && deck>=26 && deck<=47); ++setups; }
s32 SzDuel_GetCamDist(s32 card) { CHECK(card==61); return 88; }
s32 SzDuel_New2Xax(s32 id) { CHECK(id==61); return id+10; }
s32 SzDuel_GetMsgName(s32 id) { return id+1000; }
CardConstInfo *SzDuel_GetCardConstInfo(s32 id) { static u32 data[32]; CHECK(id==61); return (void *)data; }
s32 ShFace_Request(void *arg) { CHECK(arg==&campaignWork.opponentFace); return 1; }
void ShFace_Close(u8 *arg) { CHECK(arg==(u8 *)&campaignWork.opponentFace); }
s32 SzEffect_IsUse2(s32 a,s32 b) { CHECK(a==-1 && b==-1); return 0; }
s32 func_0019BEF0(const char *s) { return __builtin_strlen(s); }
s32 SzGame_SetMenuNum(s32 i,s32 n) { CHECK(i>=1 && i<=4); menu[i]=n; return 1; }
void dotr_game_push_duel(int keep) { CHECK(!keep); ++pushes; }

static int quad(void *user,const dotr_campaign_ui_quad_t *q) {
    CHECK(user==&stage && (q->texture<=1 || q->texture==DOTR_CAMPAIGN_UI_SOLID ||
                           q->texture==DOTR_CAMPAIGN_UI_VMU));
    if(q->texture==DOTR_CAMPAIGN_UI_VMU) {
        ++vmu_count;
        vmu_width=q->corners[3].x-q->corners[0].x;
        CHECK(q->corners[0].x+q->corners[3].x==1188);
        CHECK(q->corners[0].y+q->corners[3].y==748+2*(128-campaignWork.iconSlide/2));
        CHECK(vmu_width==q->corners[3].y-q->corners[0].y);
    }
    ++quads;
    return fail==1 ? -ENOSPC : map_packets_quad(q);
}
static int width(void *user,int id) {
    CHECK(user==&stage && id>0);
    const int pixels=map_packets_width(id);
    CHECK(pixels>0);
    return fail==2 ? -ENODATA : real_width ? pixels : id>=1000 ? 310 : 120;
}
static int text(void *user,const dotr_map_text_t *t) {
    int rc=map_packets_text(t);
    if(rc && !error) error=1000000*(t->kind+1)+100*t->value-rc;
    CHECK(!rc);
    CHECK(user==&stage && t->scale_x>0 && t->scale_x<=1 && t->scale_y==1);
    if(t->kind==DOTR_MAP_MESSAGE) {
        ++messages;
        if(t->value>=3049) {
            CHECK(t->value==3049+help && t->color[0]==(help==2 ? 255 : 64));
            ++help;
        }
        if(!real_width && t->value==1060) CHECK(t->scale_x==248.0f/310);
        if(!real_width && t->value==1061) CHECK(t->scale_x==246.0f/310);
    }
    return 0;
}
static int button(void *user,unsigned key,int x,int y) {
    CHECK(!map_packets_button(key,x,y));
    CHECK(user==&stage && x==538 && y==333+128-campaignWork.iconSlide/2 &&
          key==(campaignWork.unk007E ? DOTR_KEY_A : DOTR_KEY_START));
    ++prompts;
    return 0;
}
static int event(void *user,int id) {
    CHECK(user==&stage && id==0x2b0c && prompts && !messages);
    ++events;
    return 0;
}
static int dialogue(void *user,const dotr_campaign_cinema_bar_t bars[2]) {
    CHECK(user==&stage && bars && messages>=2 && stage==0);
    stage=1;
    return 0;
}
static int opponent(void *user,const dotr_map_opponent_t *o) {
    CHECK(user==&stage && stage==1 && visible && ready);
    CHECK(o->x==16 && o->y==64 && o->width==112 && o->height==144);
    CHECK(o->distance==88 && o->leader==61 && o->alpha>0 && o->alpha<=128);
    CHECK(viewStackIndex==1 && o->crop_left==146 && o->crop_width==348);
    CHECK(o->view.near_depth==1 && o->view.far_depth==512);
    CHECK(o->view.width==640 && o->view.height==448);
    CHECK(__builtin_fabsf(((f32 *)InvertView)[13]-17)<0.001f);
    CHECK(__builtin_fabsf(((f32 *)InvertView)[14]+88)<0.001f);
    stage=2;
    ++raised;
    return fail==3 ? -EIO : 0;
}
static int reward(void *user,int side,int angle,int depth) {
    check_map_camera();
    CHECK(user==&stage && stage==2 && side==(save[0]^1) && angle==-256 && depth==22);
    ++awards;
    return 0;
}
static int draw(void) {
    const dotr_campaign_map_ui_t ui={{quad,&stage},width,text,button,event,dialogue,opponent,reward};
    quads=messages=stage=prompts=help=0;
    vmu_count=0;
    map_packets_start();
    int rc=dotr_campaign_map_after(&ui);
    if(rc && !fail && !error) error=rc;
    return rc;
}

static unsigned pictures, solids, pages, labels;
int dotr_campaign_dialogue_capture_page(dotr_campaign_dialogue_frame_t *f,unsigned id,
                                       unsigned *width,unsigned *height) {
    CHECK(0); return -ENOTSUP;
}
static int picture(void *user,const dotr_campaign_ui_quad_t *q) {
    if(q->texture==DOTR_CAMPAIGN_UI_SOLID) ++solids;
    else {
        CHECK(q->texture<24);
        pictures|=1u<<q->texture;
        const dotr_campaign_ui_corner_t *a=q->corners;
        CHECK(a[0].x==a[2].x && a[1].x==a[3].x && a[0].y==a[1].y && a[2].y==a[3].y);
        CHECK(a[0].u==0 && a[0].v==0 && a[1].u==16*(a[1].x-a[0].x) &&
              a[2].v==16*(a[2].y-a[0].y));
    }
    return 0;
}
static int measure_page(void *user,int id,unsigned *width,unsigned *height) {
    *width=240; *height=66;
    return 0;
}
static int capture_page(void *user,const dotr_campaign_dialogue_frame_t *f) {
    CHECK(f->message==0x886 && f->count && f->count<=3);
    ++pages;
    return 0;
}
static int capture_label(void *user,unsigned id,int x,int y) {
    CHECK(id==0x886 || id==0x8ab || id==0x8ad || id==0x8df || (id>=195 && id<=216));
    ++labels;
    return 0;
}
static void scripts(void) {
    extern s8 practiceDuelEnd;
    CampaignWork *w=&campaignWork;
    __builtin_memset(w,0,sizeof *w);
    __builtin_memset(save,0,332);
    save[0x3c]=1;
    for(int n=0;n<=60;++n)
        CHECK(dotr_map_entry_selected(n)==(n==1 || n==2 || (n>=4 && n<=7) || n==20 || n==30));
    practiceDuelEnd=1;
    CHECK(!dotr_map_entry_selected(1));
    save[1]=save[2]=1;
    CHECK(dotr_map_entry_selected(1));
    practiceDuelEnd=0;
    dotr_map_script_t s={{picture,NULL},measure_page,capture_page,capture_label};
    const int ids[]={0x2b0c,0x2b72,0x2b86,0x2b88,0x2b8a,0x2bae,0x2f7a,
                     0x2af8,0x2ee0,0x2b84,0x2b8c,0x2b98,0x2b9a,0x2bac,0x2f62,0x2f64,0x2f76,0x2f78};
    for(unsigned i=0;i<sizeof ids/sizeof *ids;++i) {
        *(s16 *)(save+194)=ids[i];
        w->eventPictureState=1;
        w->eventPictureFade=1;
        w->eventPictureAlpha=128;
        w->eventPictureZoom=64;
        CHECK(dotr_map_script_pictures(&s,ids[i]+1)==-ESTALE);
        CHECK(!dotr_map_script_pictures(&s,ids[i]));
        if(i<7) CHECK(w->eventPictureAlpha==126);
    }
    CHECK(solids>=7 && (pictures&0xffffff)==0xdfffff);
    /* Plate 21 belongs only to the separate opening narration. */
    for(unsigned speaker=0;speaker<3;++speaker) {
        __builtin_memset(w,0,sizeof *w);
        *(s16 *)(save+194)=200;
        w->talkMessage=0x886;
        w->talkSpeaker=speaker;
        w->talkStep=1;
        CHECK(!dotr_map_script_dialogue(&s));
        CHECK(w->talkStep==2);
        w->talkStep=4;
        __builtin_memset(w->unk5380,128,sizeof w->unk5380);
        CHECK(!dotr_map_script_dialogue(&s));
    }
    CHECK(pages>=3);
}
__attribute__((noinline)) void map_ui_result(void) { __asm__ volatile("nop"); }
int main(void) {
    CampaignWork *w=&campaignWork;
    _Alignas(16) f32 map_view[36];
    CHECK(RhGeom_Init() && RhView_Init() && RhView_GetCurView(map_view));
    map_view[16]=27; map_view[17]=93; map_view[18]=81;
    CHECK(RhView_SetClipZ(3,4096) && RhView_Set(map_view));
    RhGeom_GetMatrix(original);
    __builtin_memcpy(inverse,InvertView,sizeof inverse);
    error=map_hud_test();
    CHECK(!error);
    CHECK(!map_packets_control());
    for(int side=0;side<2;side++) {
        __builtin_memset(save,0,332);
        __builtin_memset(w,0,sizeof *w);
        save[0]=side; save[0xc6]=2; save[5]=3;
        w->iconSlide=256; w->windowOpen=256; w->opponentFaceState=1;
        w->routesIdle=1; w->terrainWindowOn=1;
        w->iconUnderCursor=3; w->helpOpen=1; w->helpPick=2; w->helpStep=8;
        w->unk007E=1; w->unk0004=2; w->unk006E=1;
        ready=busy=motion=loads=setups=raised=awards=events=0;
        for(int n=0;n<46;n++) {
            /* The enemy window, not the previous arena selection, owns
             * campaignState+196. Place 2 sets name 198 -> arena 2. */
            SelectedBattleArena=-1;
            if(n==2) { ready=1; busy=0; }
            if(n==10) { w->unk5472=1; w->unk5478=1024; w->unk5474=22; }
            if(n==11) w->unk5472=0;
            *(u16 *)(save+0xc2)=n==12 ? 0x2b0c : 0;
            w->unk5481=1;
            CHECK(!draw());
            CHECK(!visible && !w->unk5481 && !w->unk5488);
            CHECK(prompts==1 && quads>150 && help==5);
            CHECK(vmu_count==1 && vmu_width==32);
            CHECK(map_packets_bytes()>128*100 && map_packets_bytes()<=quads*160);
            CHECK(w->playerDeckCost==700 && w->opponentDeckCost==701);
            CHECK(loads==1 && setups==1 && w->unk5406==2);
            CHECK(motion==(n>=2 ? n-1 : 0) && raised==motion);
            CHECK(w->unk543A==(n<2 ? 0 : n>=17 ? 128 : (n-1)*8));
            int total=0;
            for(int k=0;k<10;k++) total+=w->terrainCounts[k];
            CHECK(total==49);
            CHECK(w->terrainWindowOpen==(n>=7 ? 16 : (n+1)*2));
            Taku_Camp_Set_Go_Duel();
            CHECK(menu[1]==2 && menu[2]==side && menu[3+side]==1100 && menu[4-side]==1002);
        }
        CHECK(awards==1 && events==1);
        fail=3;
        CHECK(draw()==-EIO && !visible && motion==44);
        check_map_camera();
        fail=4;
        CHECK(draw()==-ENODATA && !visible && motion==44);
        check_map_camera();
        fail=5;
        CHECK(RhView_PushStack());
        CHECK(draw()==-EBUSY && viewStackIndex==1 && !visible && motion==44);
        CHECK(RhView_PopStack());
        check_map_camera();
        fail=2;
        CHECK(draw()==-ENODATA && !stage);
        fail=1;
        CHECK(draw()==-ENOSPC && quads==1 && !stage);
        fail=0;
        w->windowOpen=0; w->unk007E=0; w->terrainWindowOn=0;
        for(int n=0;n<8;n++) CHECK(!draw());
        CHECK(!w->terrainWindowOpen && motion==44);
        w->iconUnderCursor=1; w->unk007E=1;
        const int widths[]={34,38,40,44};
        for(int i=0;i<4;i++) {
            w->iconSlide=256-20*i;
            CHECK(!draw() && vmu_count==1 && vmu_width==widths[i]);
        }
        w->unk007E=0;
        w->iconSlide=256;
        for(int i=0;i<4;i++) CHECK(!draw());
        CHECK(vmu_width==32 && campaignSystemIcons[19]==578 && campaignSystemIcons[21]==610);
        campaignMoveDone=1;
        CHECK(!draw() && !quads);
        campaignMoveDone=0;
    }
    CHECK(pushes==92);
    real_width=1;
    const int arenas[22]={19,0,2,9,8,4,7,10,3,6,5,1,11,12,13,0,14,0,15,16,17,18};
    for(int side=0;side<2;side++) {
        save[0]=side;
        for(int place=0; place<22; place++) {
            save[0xc6]=place;
            SelectedBattleArena=-1;
            w->terrainWindowOn=1;
            CHECK(!draw());
            int arena=(place==11 && side) ? 21 : arenas[place];
            CHECK(SelectedBattleArena==arena);
            Taku_Camp_Set_Go_Duel();
            CHECK(menu[1]==arena && menu[2]==side && menu[3+side]==1100 && menu[4-side]==1000+arena);
        }
    }
    CHECK(pushes==136);
    w->unk5472=1;
    w->talkStep=4;
    w->talkSpeaker=1;
    w->unk53B2=0;
    w->iconSlide=256;
    w->unk007E=1;
    int status=map_present_test();
    if(!error) error=status;
    CHECK(!status);
    CHECK(w->unk53B2==3);
    scripts();
    map_ui_result();
    return 0;
}
