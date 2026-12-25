/* The Main_Init camera and fade lifecycles. No replacement math or camera. */
#include "common.h"
#include "dreamcast/game_clock.h"
#include "dreamcast/campaign_clock.h"
#include "dreamcast/practice_mode.h"
extern f32 identityMatrix[4];
extern u16 gSzView_wFrame;
static unsigned cases, failures, first_line;
static void check_line(int test, unsigned line) {
    ++cases;
    if (!test) {
        if (!failures) first_line=line;
        ++failures;
    }
}
#define check(test) check_line((test), __LINE__)
u8 SzGame_GetFrameSpeed(void) { return 1; }
s32 TaLogic_AdjustLogicData(void *p) { (void)p; return 0; }
s32 TaTuto_IsTuto(s32 side) { (void)side; return 1; }
/* Track and model-relative cameras are not part of this move. */
s32 SzModel_GetCenter(s32 i, void *p) { (void)i; (void)p; check(0); return 0; }
s32 SzModel_GetRot(s32 i, void *p) { (void)i; (void)p; check(0); return 0; }
s32 SzModel_GetPos(s32 i, void *p) { (void)i; (void)p; check(0); return 0; }

/* Test both the original move and the native lesson handoff using the
 * resident vectors and the real request queue. */
static void lesson_camera(int side, float *polar) {
    extern f32 D_002910C0[4], D_002910D0[4];
    DuelPlayer *player = DUEL_PLAYER(side);
    player->cursorX = 3;
    player->cursorZ = side ? 0 : 6;
    player->cursorHeight = 40;
    player->cameraOrbit[0] = 200;
    player->cameraOrbit[1] = side ? 0xc000 : 0x4000;
    player->cameraOrbit[2] = 0x2000;
    float look[4] = {D_002910D0[0], player->cameraOrbit[1]*(3.1415927f/32768),
                     D_002910D0[2], 0};
    SzView_FreeRequest(-1,-1);
    /* Three lesson entries, a later turn and an ordinary duel. The
     * first step runs under black; the reveal overlaps steps 2..32. */
    for(int run=0; run<5; ++run) {
        DUEL_PLAYER(0)->duelistId=DUEL_PLAYER(1)->duelistId=
            run<3 ? 0x20+run : (run==3 ? 0x20 : 100);
        check(SzView_SetCP(0,D_002910C0) && SzView_SetLookSP(0,look));
        SzDuel_InitTurn(run!=3,side);
        check(polar[0]==50 && polar[2]==1.5706217288970947f);
        for(int i=1; i<=32; ++i) {
            check(SzView_InqRequest(-1,-1)!=NULL);
            SzView_DoRequest(-1,-1);
            const float *target = (const float *)SzView_GetCP(0);
            const float t = i/32.0f;
            check(target[0]==0 && target[1]==40*t && target[2]==(side?-150:150)*t);
            check(polar[0]==50+150*t && __builtin_fabsf(polar[1]-look[1])<.00001f);
            check(__builtin_fabsf(polar[2]-(look[2]+t*(3.1415927f/4-look[2])))<.00001f);
        }
        check(!SzView_InqRequest(-1,-1));
    }
}
#ifdef DOTR_CAMERA_DISC
extern int printf(const char *,...);
#else
static _Alignas(16) u8 storage[0x8c0];
static int fail_alloc, releases;
s32 SzMem_Alloc(s32 size) {
    check(size == sizeof storage);
    __builtin_memset(storage, 0xa5, sizeof storage);
    return fail_alloc ? 0 : (s32)storage;
}
void SzMem_Free(s32 p) { check(p == (s32)storage); ++releases; }
#endif
__attribute__((noinline)) int camera_result(void) { return failures != 0; }
int main(void) {
    dotr_hand_clock_t hand = {0};
    check(dotr_hand_ticks(&hand,0xfffffffeu,1)==1);
    check(dotr_hand_ticks(&hand,1,0)==1);
    check(dotr_hand_ticks(&hand,4,0)==2);
    check(dotr_hand_ticks(&hand,8,0)==2);
    check(dotr_hand_ticks(&hand,16,0)==2);
    check(dotr_hand_ticks(&hand,20,1)==1);
    check(dotr_hand_ticks(&hand,120,0)==1);
    check(dotr_stone_zoom_sample(0,1)==0);
    for(unsigned start=0;start<2;++start)
    for(unsigned a=2;a<=8;++a)
    for(unsigned b=2;b<=8;++b)
    for(unsigned c=2;c<=8;++c) {
        dotr_campaign_clock_t spin={.event=0x2724,.refresh=0xfffffffc,.half=start};
        const unsigned gaps[]={a,b,c};
        int angle=-32000, zoom=4096;
        int previous=dotr_stone_spin_sample(angle,start);
        int eye=dotr_stone_zoom_sample(zoom,start);
        for(unsigned i=0;i<3;++i) {
            int n=dotr_campaign_sample(&spin,spin.refresh+gaps[i],0x2724);
            angle-=768*n;
            zoom-=16*n;
            int shown=dotr_stone_spin_sample(angle,spin.half);
            int visible=dotr_stone_zoom_sample(zoom,spin.half);
            check((uint16_t)(previous-shown)==384*gaps[i]);
            check(eye-visible==8*gaps[i]);
            previous=shown;
            eye=visible;
        }
    }
    dotr_campaign_clock_t clock = {0};
    check(dotr_campaign_sample(&clock,0xfffffffeu,0x2724)==1);
    check(dotr_campaign_sample(&clock,1,0x2724)==1);
    check(dotr_campaign_sample(&clock,4,0x2724)==2);
    check(dotr_campaign_sample(&clock,8,0x2724)==2);
    check(dotr_campaign_sample(&clock,16,0x2738)==1);
    check(dotr_campaign_sample(&clock,24,0x2738)==4);
    check(dotr_campaign_sample(&clock,33,0x2738)==4);
    check(dotr_campaign_sample(&clock,45,0x2738)==4);
    for (unsigned ticks=1; ticks<=4; ++ticks) {
        check(dotr_opening_draw_ticks(dotr_opening_draw_code(-1,ticks))==ticks);
        check(dotr_opening_draw_code(-2,ticks)==-2);
        check(dotr_opening_draw_code(-3,ticks)==-3);
        check(dotr_opening_draw_code(0,ticks)==0);
    }
    for(unsigned left=0; left<102; ++left)
        for(unsigned right=0; right<102; ++right)
            check(dotr_lesson_pair(left,right)==
                  (left==right && (left==32 || left==33 || left==34)));
    check(dotr_campaign_sample(&clock,240,0x2738)==1);
    check(dotr_campaign_sample(&clock,244,0x2742)==1);
    check(dotr_campaign_sample(&clock,248,0x2742)==2);
    check(dotr_campaign_sample(&clock,252,0x2756)==1);
    check(dotr_campaign_sample(&clock,256,0x2756)==1);
    check(!views[0] && !SzView_GetRel(0) && SzView_Create(-1)==0 && SzView_Create(1)==0);
#ifndef DOTR_CAMERA_DISC
    fail_alloc=1; check(!SzView_Create(0) && !views[0]); fail_alloc=0;
#endif
    check(SzView_Create(0) && views[0] && !(views[0]&15));
    if(views[0]) {
        u8 *p=(u8 *)views[0];
        f32 *v=(f32 *)p;
        /* atan2/asin and FSRRA produce approximate angles and unit axes.
         * At radius 300 this budget is under 0.005 world units. */
        check(v[0]==300 && __builtin_fabsf(v[1]-1.5707963f)<1.45e-5f &&
              __builtin_fabsf(v[2])<8.2e-6f);
        check(__builtin_fabsf(v[4])<2e-6f && __builtin_fabsf(v[5])<2e-6f &&
              __builtin_fabsf(v[6]+1.0f)<2e-6f && v[7]==0);
        check(SzView_GetRel(0)==(Vec4f *)(p+16) && !SzView_GetRel(-1) && !SzView_GetRel(1));
        check(v[8]==0 && v[9]==50 && v[10]==300 && v[11]==1);
        check(v[12]==0 && v[13]==50 && v[14]==0 && v[15]==1);
        check(v[17]==800 && v[18]==1 && v[19]==.94f && v[20]==1 && v[21]==4096);
        check(gSzView_wFrame==300 && identityMatrix[0]==0 && identityMatrix[1]==0 &&
              identityMatrix[2]==1 && identityMatrix[3]==0);
        for(int i=0;i<10;++i) {
            check(p[0x880+i*4]==255 && p[0x881+i*4]==255 &&
                  p[0x882+i*4]==255 && p[0x883+i*4]==0);
            check(!!SzView_InqStraightLight(0,i)==(i==9));
        }
        for(int i=1;i<3;++i) {
            f32 *r=(f32 *)(p+0x60+9*0x90+i*0x30+0x20);
            check(r[0]==0 && r[1]==0 && r[2]==1 && r[3]==0);
        }
        f32 light[12]={1,100,100,100,0,20,0,9,10,500,.75f,0};
        f32 *saved=(f32 *)(p+0x600+7*48);
        check(SzView_SetPointLight(0,7,(s32)light) && SzView_InqPointLight(0,7));
        for(int i=0;i<12;++i) check(saved[i]==(i==7 ? 1 : light[i]));
        check(SzView_SetPointLight(0,7,0) && !SzView_InqPointLight(0,7) && saved[10]==.75f);
        check(SzView_SetPointLight(0,7,1) && SzView_InqPointLight(0,7) && saved[9]==500);
        lesson_camera(0,v);
        lesson_camera(1,v);
        check(SzView_Destroy(0) && !views[0] && !SzView_Destroy(0));
#ifndef DOTR_CAMERA_DISC
        check(releases==1);
#endif
    }
    u8 *f=(u8 *)fadeSlots;
    __builtin_memset(f,0x25,24); SzFade_Init();
    for(int i=0;i<24;++i) check(f[i]==((i==7 || i==19)?0x65:0x25));
    check(SzFade_Entry(1,0,1,0,90,0) && !SzFade_Entry(1,0,1,0,90,0));
    check(f[12]==0 && f[13]==0 && f[14]==0 && f[15]==128 &&
          f[16]==1 && f[17]==0 && f[18]==90 && f[19]==0 && f[20]==0x24);
    check(SzFade_SetKillFlag(1) && f[19]==0x80);
    check(SzFade_SetPauseFlag(1,1) && f[20]==0x25);
    check(SzFade_GetRestCount(1)==90 && SzFade_IsDoing(1));
    check(SzFade_SetPauseFlag(1,0) && f[20]==0x24 && SzFade_Destroy(1));
    check(!SzFade_IsDoing(0) && SzFade_GetRestCount(1)==-1);
    check(SzFade_Entry(0,1,1,0,60,0));
    dotr_mode_fade_sync(0xfffffff0u);
    dotr_mode_fade_sync(0x10u);
    check(SzFade_GetRestCount(0)==44);
    SzFade_SetPauseFlag(0,1);
    dotr_mode_fade_sync(120);
    check(SzFade_GetRestCount(0)==44);
    SzFade_SetPauseFlag(0,0);
    dotr_mode_fade_sync(200);
    dotr_mode_fade_sync(288);
    check(SzFade_GetRestCount(0)==0 && SzFade_Destroy(0));
    check(SzFade_Entry(0,0,1,0,60,0));
    dotr_mode_fade_sync(500);
    dotr_mode_fade_sync(620);
    check(SzFade_GetRestCount(0)==60 && SzFade_Destroy(0));
    /* A new outgoing transition must not inherit the previous deadline.
     * Loading holds the incoming fade while the outgoing fade advances. */
    check(SzFade_Entry(0,1,1,0,60,0) && SzFade_Entry(1,0,1,0,60,0));
    check(SzFade_SetPauseFlag(1,1));
    dotr_mode_fade_sync(800);
    dotr_mode_fade_sync(907);
    check(SzFade_GetRestCount(0)==7 && SzFade_GetRestCount(1)==60);
    dotr_mode_fade_sync(930);
    check(!SzFade_GetRestCount(0) && SzFade_Destroy(0));
    check(SzFade_SetPauseFlag(1,0));
    dotr_mode_fade_sync(1400);
    check(SzFade_GetRestCount(1)==60);
    dotr_mode_fade_sync(1460);
    check(SzFade_GetRestCount(1)==30);
    check(SzFade_SetPauseFlag(1,1) && SzFade_SetPauseFlag(1,0));
    dotr_mode_fade_sync(1810);
    check(SzFade_GetRestCount(1)==30);
    dotr_mode_fade_sync(1870);
    check(!SzFade_GetRestCount(1) && SzFade_Destroy(1));
    check(SzFade_Entry(0,1,1,0,16,0));
    dotr_mode_fade_sync(1000);
    dotr_mode_fade_sync(1032);
    check(SzFade_GetRestCount(0)==16 && SzFade_Destroy(0));
    /* Both the real fade writer and the real sort/alpha code. */
    _Alignas(16) u64 packet[18];
    const u8 color[4]={0x11,0x22,0x33,0x44};
    const u8 blend[4]={0x44,0x48,0x42,0x84};
    for(int i=0;i<4;++i) {
        __builtin_memset(packet,0xa5,sizeof packet);
        check(SzFade_Draw_Pipe((s32)(packet+2),i,(s32)color,0x89abcdef)==(s32)(packet+18));
        check(packet[0]==0xa5a5a5a5a5a5a5a5ULL && packet[1]==packet[0]);
        check(packet[10]==(0x8000000000ULL|blend[i]) && packet[11]==0x42);
        check(packet[12]==0x3f80000044112233ULL && packet[13]==1);
        check(packet[14]==0x00abcdef72006c00ULL && packet[15]==4);
        check(packet[16]==0x00abcdef8e009400ULL && packet[17]==4);
    }
#ifdef DOTR_CAMERA_DISC
    printf("DOTR camera-startup %s cases=%u failures=%u\n", failures?"FAIL":"PASS",cases,failures);
#endif
    return camera_result();
}
