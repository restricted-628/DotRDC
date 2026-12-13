/* Compare the native map visitor with the historical draw stream on the
 * same game tables. Leader setup, math and effect consumers are controlled. */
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

int Taku_Camp_3D_LeaderModel(int cursor) { ++leaders; return cursor; }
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
        }
        starts = leaders = ships = 0;
        for (unsigned frame = 0; frame < 36; ++frame) {
            visits = 0;
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
            int end = Taku_Camp_3D(0);
            check(end == visits * 32);
#else
            check(dotr_campaign_capture_map(record, &visits) == 0);
#endif
            check(leaders == frame + 1 && ships == leaders);
            check(starts == 1 && visits >= 33);
            mix(visits); mix(campaignWork.shipPoint); mix(campaignWork.shipT);
            mix(campaignWork.shipState); mix(campaignWork.routesIdle);
        }
        check(campaignWork.shipState == 3 && campaignWork.shipPoint == 3);
        check(campaignWork.routes[0][1].state == 3 && campaignWork.routes[1][1].state == 3);
    }
    /* Negative tests below deliberately submit a different prefix. */
    digest = trace;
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
    return 0;
}
