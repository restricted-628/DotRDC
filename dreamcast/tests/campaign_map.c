/* Compare the native map visitor with the historical draw stream on the
 * same game tables. Model setters, math and effect consumers are controlled. */
#include "common.h"
#include "campaign.h"
#include "dreamcast/campaign_draw.h"
#include <errno.h>

_Alignas(32) u8 dotr_campaign_work[0x10000];
extern u8 save[332] __asm__("_campaignState");
static volatile unsigned checks, failures, digest;
static unsigned trace = 2166136261u;
static unsigned visits, ships, starts, leaders, refuse;
static void check(int ok) { ++checks; if (!ok) ++failures; }
static void mix(unsigned x) { trace = (trace ^ x) * 16777619u; }

#ifdef DOTR_MAP_LEADER_TEST
static int leader_card=60;
static unsigned setters;
s32 SzData_GetCurrentDeck(s32 side) { check(!side); return 2; }
s32 SzData_GetLeader(s32 side,s32 deck) { check(!side && deck==2); return leader_card; }
Vec4f *SzView_GetSP(s32 index) { static Vec4f eye; check(!index); return &eye; }
void Ex3d_GetPointOnScreen(void *p,f32 x,f32 y) { (void)p; (void)x; (void)y; }
void Ex3d_IntersectP(void *plane,void *start,void *end,void *out) {
    (void)plane; (void)start; (void)end;
    __builtin_memset(out,0,16);
}
s32 SzModel_SetDeform(s32 slot,s32 value) { check(slot==30 && value==1 && setters++==0); return 1; }
s32 SzModel_SetDeformRatio(s32 slot,s8 value) { check(slot==30 && value==32 && setters++==1); return 1; }
s32 SzModel_SetScale(s32 slot,void *p) {
    float *v=p;
    check(slot==30 && v[0]==0.5f && v[1]==0.5f && v[2]==0.5f && setters++==2);
    return 1;
}
s32 SzModel_SetPos(s32 slot,void *p) {
    check(slot==30 && p==campaignWork.leaderPos && setters++==3);
    for(unsigned i=0;i<3;++i) mix((unsigned)(int)(campaignWork.leaderPos[i]*256));
    return 1;
}
s32 SzModel_SetRotC(s32 slot,void *p) {
    int *rot=p;
    check(slot==30 && !rot[0] && rot[1]==campaignWork.leaderAngle+32768 && !rot[2] && setters++==4);
    mix(rot[1]);
    return 1;
}
s32 SzModel_SetAlpha(s32 slot,u8 a) {
    check(slot==30 && a==campaignWork.leaderAlpha && setters++==5);
    mix(a);
    return 1;
}
s32 SzModel_SetDrawFlag(s32 slot,s32 on) {
    check(slot==30 && on==1 && !campaignWork.leaderAngle && setters==6);
    setters=0;
    ++leaders;
    return 1;
}
#else
int Taku_Camp_3D_LeaderModel(int cursor) { ++leaders; return cursor; }
#endif
s32 SzEffect_IsUse2(s32 group, s32 card) { return 0; }
s32 SzEffect_Entry(s32 group, s32 card, s32 mode, s32 from, s32 target) {
    if (card == 0x193) ++starts;
    mix(card); mix(mode);
    return 0;
}
f32 func_001A6C18(f32 y, f32 x) { return (y - x) * 0.01f; }
s32 func_001A22C0(f32 v) { return (s32)v; }

static int record(void *ctx, unsigned slot, const float *pos, const int *rot) {
    if (refuse) return -EIO;
#ifdef DOTR_MAP_BIND_TEST
    extern void check_map_placement(unsigned);
    check_map_placement(slot);
#endif
    check(ctx == &visits);
    if (visits < 6) check(slot == visits + 34);
    ++visits;
    mix(slot);
    if (pos) {
        unsigned xyz[3];
        __builtin_memcpy(xyz, pos, sizeof xyz);
        for (int i = 0; i < 3; ++i) mix(xyz[i]);
    }
    if (rot) {
        ++ships;
        check(pos && !rot[0] && !rot[2]);
        mix(rot[1]);
    }
    return 0;
}
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
s32 SzModel_Draw_Pipe(s32 p, s32 slot, s32 pos, s32 rot, s32 scale, s32 header, s32 flags) {
    record(&visits, slot, (const float *)pos, (const int *)rot);
    return p + 32;
}
#endif

__attribute__((noinline)) void map_result(void) { __asm__ volatile("nop"); }
void map_fixture(void) {
    __builtin_memset(save,0,332);
    __builtin_memset(&campaignWork,0,sizeof campaignWork);
    campaignWork.shipOn=1;
    campaignWork.routes[0][15].count=3;
    campaignWork.routes[0][1].state=3;
    campaignWork.routes[0][1].count=63;
}
int main(void) {
    static const unsigned routes[] = {15,0,4,5,11};
    for (unsigned dest = 0; dest < 5; ++dest) {
        __builtin_memset(save,0,332);
        __builtin_memset(&campaignWork,0,sizeof campaignWork);
        save[0] = dest & 1;
#ifdef DOTR_MAP_LEADER_TEST
        save[199] = dest==0 ? 1 : dest==1 ? 3 : dest==2 ? 4 : 0;
        save[200] = dest<3 ? 2 : 0;
        campaignWork.leaderShow = campaignWork.leaderMoveState = dest<3;
#endif
        campaignWork.unk018C = dest == 4;
        campaignWork.shipTo = dest;
        campaignWork.shipOn = campaignWork.shipState = 1;
        CampaignRoute *ship = &campaignWork.routes[dest >= 2][routes[dest]];
        ship->count = 3;
        for (int i = 0; i < 4; ++i) {
            ship->x[i] = i * 10; ship->z[i] = i * i;
        }
        for (int side = 0; side < 2; ++side) {
            CampaignRoute *r = &campaignWork.routes[side][1];
            *r = *ship;
            r->state = side + 1;
#ifdef DOTR_MAP_LEADER_TEST
            campaignWork.routes[side][3]=*ship;
#endif
        }
        starts = leaders = ships = 0;
        for (unsigned frame = 0; frame < 36; ++frame) {
            visits = 0;
#ifdef DOTR_MAP_LEADER_TEST
            campaignWork.leaderAlpha = frame<=32 ? frame*4 : 128;
#endif
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
            int end = Taku_Camp_3D(0);
            check(end == visits * 32);
#else
            check(dotr_campaign_capture_map(record, &visits) == 0);
#endif
            check(leaders == frame + 1 && ships == leaders);
#ifdef DOTR_MAP_LEADER_TEST
            if(dest<2 && frame<12) {
                check(campaignWork.leaderPos[0]==(dest ? 30.0f-2.5f*frame : 2.5f*frame));
                check(campaignWork.leaderT==((frame+1)%4)*256);
            }
            if(dest<2 && frame>=11) check(campaignWork.leaderMoveState==3);
            if(dest==2) check(campaignWork.leaderT==(frame+1)*16);
#endif
            check(starts == 1 && visits >= 33);
            mix(visits); mix(campaignWork.shipPoint); mix(campaignWork.shipT);
            mix(campaignWork.shipState); mix(campaignWork.routesIdle);
        }
        check(campaignWork.shipState == 3 && campaignWork.shipPoint == 3);
        check(campaignWork.routes[0][1].state == 3 && campaignWork.routes[1][1].state == 3);
    }
    /* Negative tests below deliberately submit a different prefix. */
    digest = trace;
#if defined(DOTR_MAP_LEADER_TEST) && !defined(DOTR_DC_LEGACY_SCREEN_TEST)
    save[199]=1; save[200]=2;
    campaignWork.leaderShow=1;
    campaignWork.leaderMoveState=1;
    campaignWork.leaderPoint=62;
    campaignWork.leaderT=768;
    campaignWork.routes[0][1].count=63;
    check(Taku_Camp_3D_LeaderModel(0)==0 && campaignWork.leaderPoint==63);
    check(Taku_Camp_3D_LeaderModel(0)==0 && campaignWork.leaderMoveState==3);
    campaignWork.leaderPoint=-1;
    check(Taku_Camp_3D_LeaderModel(0)==-ERANGE);
    campaignWork.leaderPoint=0;
    campaignWork.routes[0][1].count=0;
    check(Taku_Camp_3D_LeaderModel(0)==-ERANGE);
    campaignWork.routes[0][1].count=3;
    leader_card=683;
    check(Taku_Camp_3D_LeaderModel(0)==-ERANGE && leaders==38);
    leader_card=60;
    leaders=36;
#endif
#ifndef DOTR_DC_LEGACY_SCREEN_TEST
    check(dotr_campaign_capture_map(NULL, NULL) == -EINVAL);
    refuse = 1;
    check(dotr_campaign_capture_map(record, &visits) == -EIO && leaders == 36);
    refuse = 0;
    campaignWork.routes[1][1].count = 64;
    check(dotr_campaign_capture_map(record, &visits) == -ERANGE && leaders == 36);
    campaignWork.routes[1][1].count = 3;
    campaignWork.routes[1][1].state = 2;
    campaignWork.routeDrawn[1][1] = -1;
    check(dotr_campaign_capture_map(record, &visits) == -ERANGE && leaders == 36);
    campaignWork.shipTo = -1;
    check(dotr_campaign_capture_map(record, &visits) == -EINVAL);
#endif
    map_result();
    return failures != 0;
}
