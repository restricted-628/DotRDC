/* Run the resident debug/message initializers and the first font packets. */
#include "common.h"
extern u8 debugState[], debugFlags, textState[], MessageArray[], textColors[][16], textAlphas[][16];
extern s32 nSaveCount;
static unsigned cases, failures;
static void check(int truth) { ++cases; failures += !truth; }
/* Cold startup owns no live pack or loose allocation. */
void SzMem_Free(s32 block) { check(0); }
#ifdef DOTR_STARTUP_DISC
extern int printf(const char *, ...);
extern int setenv(const char *, const char *, int), unsetenv(const char *);
#else
static int effect;
unsigned char *dotr_disc_env(const char *s) {
    return effect && !__builtin_strcmp(s,"EFFECT") ? (u8 *)"" : NULL;
}
#endif
static u64 packet[100] __attribute__((aligned(16)));
static int getdraw(s32 packet_arg,s32 slot,s32 x,s32 y,void *raw,s32 color) {
    s32 *r = raw;
    check(slot==29 && x==-3 && y==13 && color==0x1234 && r[0]==1728 &&
          r[1]==1824 && r[2]==44 && r[3]==11);
    return packet_arg+8;
}
__attribute__((noinline)) int dotr_startup_result(void) { return failures!=0; }
int main(void) {
    unsigned bad;
    for(int enabled=0;enabled<2;enabled++) {
#ifdef DOTR_STARTUP_DISC
        if(enabled) check(setenv("EFFECT","0",1)==0); else check(unsetenv("EFFECT")==0);
#else
        effect=enabled; check(1);
#endif
        __builtin_memset(debugState,0xa5,48);
        nSaveCount=99;
        SzDebug_Init();
        bad=0;
        for(int i=0;i<48;i++) bad+=debugState[i]!=(i==4?20:i==40?2:i==44?2*enabled:0);
        check(!bad && nSaveCount==99 && SzDebug_GetActiveModel()==20 && SzDebug_GetActiveMenu()==0);
        SzDebug_SetHideFlag(3);
        check(SzDebug_IsHide() && !SzDebug_IsEffect() && debugFlags==(2*enabled+1));
        debugFlags|=4; SzDebug_SetHideFlag(2);
        check(SzDebug_IsHide() && SzDebug_IsEffect() && debugFlags==(2*enabled+4));
    }
    __builtin_memset(textState,0xa5,0x27c);
    SzMsg_Initialize(); bad=0;
    for(int i=0;i<0x27c;i++) bad+=textState[i]!=0;
    check(!bad && !SzMsg_GetInfo(-1) && !SzMsg_GetInfo(30));
    for(int i=0;i<30;i++) check(SzMsg_GetInfo(i)==MessageArray+20*i);
    SzText_Init();
    check(SzText_InitClutManage(100,1)==32 && SzText_GetClutGsAddr(31)==100);
    check(SzText_GetClutGsAddr(2)==-1 && SzText_GetClutGsAddr(1)==131);
    for(int pass=0;pass<2;pass++) {
        int size=-1, start=0x123+pass*100, cbp=0x123+pass*3;
        __builtin_memset(packet,0xcd,sizeof(packet));
        int end=SzMsg_Init_Pipe((int)packet,pass,start,&size);
        s32 *state=(s32 *)textState;
        check(end==(int)(packet+66) && packet[66]==0xcdcdcdcdcdcdcdcdULL);
        check(state[0]==640 && state[1]==384 && state[2]==10 && state[3]==9);
        check(state[4]==cbp && state[5]==start+(pass?0:32) && state[6]==pass &&
              size==0x1e0+(pass?0:32) && state[157]==0xfffffb && *(u16 *)(textState+0x278)==0);
        for(int i=0;i<3;i++) {
            u64 *p=packet+22*i; u8 *colors=(u8 *)(p+14);
            check(p[0]==0x1000000a && p[1]==0x5100000a11000000ULL &&
                  p[4]==((u64)(0x10000+cbp+i)<<32) && p[12]==0x0800000000008004ULL);
            bad=0;
            for(int j=0;j<16;j++)
                for(int ch=0;ch<4;ch++) bad+=colors[4*j+ch]!=(ch==3?textAlphas[i][j]:textColors[i][j]);
            check(!bad);
        }
    }
    __builtin_memset(packet,0xcd,sizeof(packet));
    int end=SzMsg_LoadFont_Pipe((int)packet,29,58,5,9);
    s32 *record=SzMsg_GetInfo(29);
    check(end==(int)packet+368 && record[1]==5 && record[2]==9 && record[3]==22 && record[4]==22);
    unsigned hash=2166136261u;
    for(int i=0;i<242;i++) hash=(hash^((u8 *)(packet+14))[i])*16777619u;
    check(hash==0x7a383f7du && packet[46]==0xcdcdcdcdcdcdcdcdULL);
    check(SzMsg_LoadFont_Pipe(end,29,58,7,11)==end && record[1]==5);
    check(SzMsg_DrawRatioX_Pipe(16,29,-3,13,2.0f,0.5f,0x1234,(void (*)(void))getdraw)==24);
    SzMsg_Free(29);
    check(!((u32)record[0]>>31));
#ifdef DOTR_STARTUP_DISC
    printf("DOTR message-startup %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
#endif
    return dotr_startup_result();
}
