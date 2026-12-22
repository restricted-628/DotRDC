/* Real battle initializer, view, model flag setters and game CD queue. */
#include "common.h"
#include "dreamcast/file_disc.h"
#include "battle_oracle.h"
extern int printf(const char *,...);
extern void thd_pass(void);
extern s32 battleLoadedStage;
static _Alignas(16) u8 models[84][0x210];
static unsigned cases,failures;
static void check(int ok) { ++cases; if(!ok) { ++failures; printf("DOTR battle check %u failed\n",cases); } }
static void drain(void) {
    unsigned start=dotr_disc_time_us();
    while(SzFile_InqRequest(-1) && dotr_disc_time_us()-start<5000000u) {
        SzFile_DoRequest(); thd_pass();
    }
    check(!SzFile_InqRequest(-1));
}
static void camera(int stage) {
    const u8 *data=(const u8 *)SzBattle_InqCamera();
    unsigned h=2166136261u;
    check(data!=0);
    if(data) {
        for(unsigned i=0;i<expected[stage][0];++i) h=(h^data[i])*16777619u;
        check(h==expected[stage][1]);
    }
}
int main(void) {
    SzMem_Init(); dotr_game_start_environment(); SzFile_Init(); check(RhFile_Init());
    check(SzView_Create(0));
    for(int i=0;i<84;++i) modelSlots[i]=(void *)models[i];
    SzBattle_Initialize();
    check(SzBattle_InqEntry(0)==-1 && SzBattle_InqEntry(1)==-1);
    for(int s=0;s<10;++s) {
        SzBattle_Init(s);
        check(battleLoadedStage==s && !SzBattle_InqCamera() && SzFile_InqRequest(0x400));
        for(int i=0;i<84;++i) check(!!SzModel_GetDrawFlag(i)==(i>=7 && i<20));
        for(int i=8;i<20;++i)
            check(!!(models[i][0x20c]&0x80)==((s==4)?i==9:!(s==2 && i==9)));
        check(SzView_InqStraightLight(0,9)!=0 && SzEffect_GetBlackOutForMonster()==128);
        drain(); camera(s);
    }
    s32 last=SzBattle_InqCamera();
    SzBattle_Init(-1); SzBattle_Init(10);
    check(last && SzBattle_InqCamera()==last && battleLoadedStage==9 && !SzFile_InqRequest(-1));
    SzBattle_Init(2); SzBattle_Init(4); drain(); camera(4);
    SzBattle_Init(1); SzBattle_Initialize(); drain(); check(!SzBattle_InqCamera());
    SzBattle_Init(3); drain(); camera(3); SzBattle_Initialize(); check(!SzBattle_InqCamera());
    check(RhFile_Term() && SzView_Destroy(0));
    printf("DOTR battle-stage %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
    return !!failures;
}
