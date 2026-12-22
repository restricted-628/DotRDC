/* Real lesson selection, save setup, mode scheduling, fade and help backup.
   Only the sound-driver calls are captured; texture slots start empty. */
#include "common.h"
#include "campaign.h"
#include "practice_decks.h"

extern s8 campaignHelpFlag;
extern u8 soundState_2[];
extern u8 campaign_save_bytes[] __asm__("_campaignState");
extern u8 game_state_bytes[] __asm__("_gameState");
static u8 expected_backup[0xffa0];
static volatile unsigned checks, failures, first_bad;
static unsigned fades, outputs;
static int last_output;
static void check(int ok) {
    ++checks; if (!ok) { if (!failures) first_bad=checks; ++failures; }
}
void SD_BGMFadeOut(s16 frames) { ++fades; check(frames==256); }
void SD_BGMStop(void) { check(0); }
void SD_SetOutputType(s32 type) { ++outputs; last_output=type; }
s32 __wrap_SzSound_PlayBGM(s32 n,s32 b) { (void)n; (void)b; check(0); return 0; }
void __wrap_SzMem_Free(s32 ptr) { (void)ptr; check(0); }

static void decks(int n) {
    for(int side=0;side<2;++side) {
        const u16 *deck=practice_decks[n*2+side];
        check(SzData_GetLeader(side,0)==deck[0]);
        for (int i=0;i<40;++i) check(SzData_GetCardNo(side,0,i)==deck[i+1]);
    }
    check(SzGame_GetMenuNum(1)==0 && SzGame_GetMenuNum(2)==0);
    check(SzGame_GetMenuNum(3)==32+n && SzGame_GetMenuNum(4)==32+n);
}
static unsigned char *mode_state(void) { return game_state_bytes; }
static void prepare_mode(void) {
    unsigned char *g=mode_state();
    g[0x222]=2;  /* stack base */
    g[0x1fb]=g[0x1fc]=0x6d;
    g[0x21f]=g[0x220]=g[0x221]=0x6d;
    SzFade_Init();
    soundState_2[8]=1;
}
static void transition(int push) {
    unsigned char *g=mode_state();
    check(g[0x21f]==254 && g[0x220]==1 && g[0x221]==push);
    check(g[0x1fb+push]==0 && g[0x1fc-push]==0x6d);
}

__attribute__((noinline)) int campaign_practice_result(void) { return failures!=0; }
int main(void) {
    unsigned char *state=campaign_save_bytes;
    for(int n=0;n<5;++n) for(int replace=0; replace<2; ++replace) {
        unsigned before=fades;
        prepare_mode();
        practiceDuelFlag=n;
        practiceDuelEnd=0;
        SzData_SetRoseFlag(replace);
        Taku_Camp_Go_Practice_Duel(replace);
        decks(n);
        check(practiceDuelFlag==(n<2?n+1:n==2?0:n) && practiceDuelEnd==(n==2));
        check(fades==before+1);
        transition(!replace);
    }
    /* One shared campaign save record, not three independent globals. */
    check((u32)&D_00299EDA==(u32)state+0xca && (u32)&winCount==(u32)state+0x3e);
    state[0xc9]=0x39; state[0xcb]=0xa7; state[0xca]=0xfe;
    u16 signed_wins=0xffd6; __builtin_memcpy(state+0x3e,&signed_wins,2);
    check(Taku_Get_Duel5_flg()==-2 && Taku_Get_WinCount()==-42);
    state[0xca]=5; check(Taku_Get_Duel5_flg()==5);
    Taku_Set_Duel5_flg();
    check(Taku_Get_Duel5_flg()==0 && state[0xc9]==0x39 && state[0xcb]==0xa7);

    const unsigned bytes=0xffa0;
    unsigned char *backup=(unsigned char *)GAME_DATA_COPY_ADDR;
    check(backup==dotr_slot_work+0x201e0);
    backup[-1]=0x58; backup[bytes]=0xb5;
    for (int pick=0;pick<=5;++pick) {
        unsigned char *live=SzData_GetData(0);
        unsigned before=fades;
        prepare_mode(); campaignHelpFlag=0;
        for (unsigned j=0;j<bytes;++j) live[j]=(j*17u+pick*31u+(j>>8)) & 255;
        Taku_Camp_Go_Help();
        check(campaignHelpFlag==1 && fades==before+1);
        transition(1);
        check(!__builtin_memcmp(backup,live,bytes) && backup[-1]==0x58 && backup[bytes]==0xb5);
        /* Term makes its own pre-lesson backup, then reapplies profile 0
           options to BOTH fresh decks. A second copy is observable. */
        live[0x88]^=0x5a;
        for (unsigned j=0;j<3;++j) SzData_SetOption(0,j,(pick>>j)&1);
        __builtin_memcpy(expected_backup,live,bytes);
        unsigned before_out=outputs;
        campaignWork.helpPick=pick; MsgPopUpID=3;
        TkCamp_Term();
        decks(pick>4?4:pick);
        check(MsgPopUpID==0x18 && outputs==before_out+2 && last_output==!((pick>>2)&1));
        for (int side=0;side<2;++side) for (int j=0;j<3;++j)
            check(SzData_GetOption(side,j)==((pick>>j)&1));
        check(!__builtin_memcmp(backup,expected_backup,bytes) &&
              backup[-1]==0x58 && backup[bytes]==0xb5);
    }
    campaignHelpFlag=0; MsgPopUpID=3;
    unsigned before=outputs;
    backup[0x88]=0x42; TkCamp_Term();
    check(MsgPopUpID==0x18 && backup[0x88]==0x42 && outputs==before);
    return campaign_practice_result();
}
