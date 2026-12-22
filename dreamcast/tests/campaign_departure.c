/* First interactive map tick after skipping or returning from Practice.
 * Drive the selected game objects; finish dialogue, file service, and
 * display retirement at controlled ticks. The visitor records requests,
 * not submitted triangles. See check_campaign_departure.sh. */
#include "common.h"
#include "campaign.h"
#include <errno.h>
_Alignas(32) u8 dotr_campaign_work[0x10000];
static u8 save[0xffa0];
void *SzData_GetData(s32 side) {return save;}
void func_00195108(void *p,s32 n) {__builtin_memset(p,0,n);}
void Ex3d_GetSurfaceC(f32 *a,f32 *b,f32 *c,f32 *out) {}
void __wrap_Taku_Coord_Set(u8 *p) {}
void __wrap_Taku_3D_2D_Set(s32 *x,s32 *y,s32 p) {*x=*y=0;}
void dotr_campaign_opening_request_narration(void){}
_Alignas(32) u8 dotr_slot_work[0x10000];
void Taku_Camp_3D_Poly_Init(void) {}
s32 SzView_SetCamera(s32 i,void *p,void *t) {return 0;}
s32 SzModel_SetDrawFlag(s32 i,s32 f){return 1;}
s32 SzModel_IsModelLoading(s32 i){return 0;}
int dotr_campaign_opening_mode_selected(void){return 1;}
int dotr_campaign_opening_mode_begin(void){return 1;}
s32 SzEffect_LoadModule(s32 k,s32 n,s32 m,void *unused){return 1;}
extern u8 state[] __asm__("_campaignState");
extern s16 CutSceneNumber;
static volatile unsigned checks, failures, first, route;
#define CHECK(x) do { ++checks; if(!(x)) {if(!failures++) first=__LINE__;} }while(0)
__attribute__((noinline)) void unexpected(void){ asm volatile("nop"); }
__attribute__((noinline)) void result(void){ asm volatile("nop"); }
int *__errno(void){static int e; return &e;}
static int entered, booked, requested, ready, queue_busy, music, polls, attempts;
int dotr_map_route_enter(void){ CHECK(!booked && !entered); if(++attempts==1) return -EAGAIN; entered=1;return 0; }
int dotr_map_route_active(void){return entered;}
int dotr_campaign_map_request(void){ CHECK(booked==1 && !requested); ++requested; return 1; }
int dotr_campaign_map_poll(void){ CHECK(requested==1); ++polls; if(polls<12) return -EAGAIN; ready=1; return 0; }
int dotr_campaign_map_step(void){return 0;}
extern int dotr_game_campaign_step(void);
extern int dotr_map_departing(void);
unsigned long long dotr_game_elapsed_us(void){return 0;}
s32 SzFile_DoRequestS(void){return 0;}
void thd_pass(void){}
s32 SzFile_InqRequestEx(void){return queue_busy;}
s32 SzData_GetCurrentDeck(s32 i){ CHECK(i==0); return 2; }
s32 SzData_GetLeader(s32 i,s32 d){ CHECK(!i && d==2); return 60; }
s32 SzDuel_New2Xax(s32 i){ CHECK(i==60); return 61; }
s32 SzModel_Preset(s32 i,s32 k,s32 x){ CHECK(i==30 && k==5 && x==61 && entered && !booked);return 1; }
s32 SzModel_SetPos(s32 i,void *p){CHECK(i==30 && p);return 1;}
s32 SzModel_SetRot(s32 i,void *p){CHECK(i==30 && p);return 1;}
s32 SzModel_Load(s32 i,s32 k,s32 x,s32 packed){ CHECK(i==30 && k==-1 && x==61 && packed && !booked);++booked;return 1;}
s32 SzView_SetStraightLightColor(s32 v,s32 s,s32 l,void *c){CHECK(v==0 && s==7 && !l && !c);return 1;}
void SzEffect_SetIntensityOnly(s32 i,f32 x){CHECK(i==7 && x==1);}
s32 SzSound_PlayBGM(s32 i,s32 mode){
    if(i==26 || i==25 || i==24) {CHECK(!entered);return 1;}
    CHECK(ready && !queue_busy && i==4 && mode==1);++music;return 1;
}
volatile unsigned slots[4][40];
#include "dreamcast/campaign_draw.h"
Vec4f *SzView_GetSP(s32 index) { static Vec4f eye; CHECK(!index); return &eye; }
void Ex3d_GetPointOnScreen(void *p,f32 x,f32 y) { (void)p; (void)x; (void)y; }
void Ex3d_IntersectP(void *plane,void *start,void *end,void *out) {
    (void)plane; (void)start; (void)end;
    __builtin_memset(out,0,16);
}
s32 SzModel_SetScale(s32 i,void *p){CHECK(i==30);return 1;}
s32 SzModel_SetDeform(s32 i,s32 f){CHECK(i==30);return 1;}
s32 SzModel_SetDeformRatio(s32 i,s8 f){CHECK(i==30);return 1;}
s32 SzModel_SetRotC(s32 i,void *p){CHECK(i==30);return 1;}
s32 SzModel_SetAlpha(s32 i,u8 a){CHECK(i==30);return 1;}
s32 SzEffect_IsUse2(s32 group,s32 card){return 0;}
static int visit(void *p,unsigned slot,const float *pos,const int *rot) {
    CHECK(slot>=34 && slot<74);
    if(slot<34 || slot>=74) return -EINVAL;
    ++slots[route][slot-34];return 0;
}
int main(void) {
    for(int after=0;after<2;++after) for(int side=0;side<2;++side) {
        route=2*after+side;
        __builtin_memset(state,0,332);
        __builtin_memset(&campaignWork,0,sizeof campaignWork);
        entered=booked=requested=ready=music=polls=attempts=0;
        /* End of the Practice return, or close the offer in New Game. */
        if(after) {
            practiceDuelEnd=1;
            TkCamp_Init(1);
            CHECK(!practiceDuelEnd && !booked);
        } else {
            TkCamp_Init(0);
            CHECK(CutSceneNumber==0x2724 && !booked);
            CutSceneNumber=0x2742;
            campaignWork.eventStep=2;
            campaignWork.eventWindowChoice=1;
            campaignWork.eventWindowState=4;
            Taku_Camp_System();
        }
        CHECK(CutSceneNumber==0x274c);
        Taku_Camp_System();
        campaignWork.cinemaState=2; Taku_Camp_System();
        campaignWork.talkStep=12; Taku_Camp_System();
        CHECK(CutSceneNumber==0x2756);
        Taku_Camp_System();
        campaignWork.talkStep=12; Taku_Camp_System();
        campaignWork.eventWindowState=4; Taku_Camp_System();
        CHECK(CutSceneNumber==0x2757);
        Taku_Camp_System();
        campaignWork.talkStep=12; Taku_Camp_System();
        CHECK(CutSceneNumber==0x2760);
        Taku_Camp_System();
        campaignWork.talkStep=12; Taku_Camp_System();
        CHECK(CutSceneNumber==0x276a);
        Taku_Camp_System();
        campaignWork.cinemaState=2; Taku_Camp_System();
        campaignWork.talkStep=12; Taku_Camp_System();
        CHECK(campaignWork.eventStep==3 && !entered);
        campaignWork.eventWindowState=4;
        campaignWork.eventWindowChoice=!side;
        Taku_Camp_System();
        CHECK(state[0]==side && CutSceneNumber==(side?0x2ee0:0x2af8));
        Taku_Camp_System();
        CHECK(campaignWork.eventStep==1);
        if(side) {
            campaignWork.talkPage=4; campaignWork.talkStep=3;
            Taku_Camp_System(); CHECK(campaignWork.unk546E==1);
            campaignWork.unk546E=5;
        }
        campaignWork.talkStep=12;
        Taku_Camp_System(); CHECK(campaignWork.eventStep==2);
        campaignWork.talkStep=14;
        Taku_Camp_System(); CHECK(campaignWork.cloudState==0x16);
        /* Retire the old renderer on the second attempt. The map then
         * outlasts one outer asset slice, followed by a busy file queue. */
        campaignWork.cloudState=0x17;
        Taku_Camp_System(); CHECK(!booked && dotr_map_departing() && campaignWork.eventStep==3);
        CHECK(!dotr_game_campaign_step());
        Taku_Camp_System(); CHECK(booked==1 && requested==1 && campaignWork.eventStep==4);
        CHECK(dotr_game_campaign_step()==-EAGAIN && !ready);
        CHECK(!dotr_game_campaign_step() && ready);
        queue_busy=1; Taku_Camp_System(); CHECK(dotr_map_departing() && !music);
        queue_busy=0; Taku_Camp_System();
        CHECK(!dotr_map_departing() && !dotr_game_campaign_step() && CutSceneNumber==100);
        CHECK(campaignWork.eventStep==1 && !campaignWork.cameraMode);
        CHECK(booked==1 && requested==1 && music==1 && attempts==2);
        CHECK(!dotr_campaign_capture_map(visit,NULL));
        for(int i=0;i<6;++i) CHECK(slots[route][i]==1);
    }
    /* Both paths should request the same roster for a given side. */
    for(int i=0;i<40;++i) {
        CHECK(slots[0][i]==slots[2][i]);
        CHECK(slots[1][i]==slots[3][i]);
    }
    result();
    return failures!=0;
}
