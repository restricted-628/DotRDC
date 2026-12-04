/* SH-4 score transition witness: state inspected by retail offsets. */
#include "common.h"

extern u8 state[0x14c] __asm__("_campaignState");
extern int campaignAct2Lock;
static volatile unsigned checks, failures, first_bad;
__attribute__((noinline)) int campaign_score_result(void) { return failures != 0; }
static void check(int b) { ++checks; if (!b) { if (!failures) first_bad = checks; ++failures; } }
static short *half(unsigned off) { return (short *)(state+off); }
static void init(unsigned place, unsigned row) {
    for(unsigned i=0;i<sizeof(state);i++) state[i]=0;
    state[0xc8]=place; *half(0xc4)=row; *half(0xc2)=-1; campaignAct2Lock=0;
}
int main(void) {
    /* The score record must not alias the live campaign work area. */
    dotr_campaign_work[0]=0x71; dotr_campaign_work[0xffff]=0x8a;
    init(4,3);
    Taku_Camp_What_WINLOSE(1);
    check(campaignAct2Lock==1); check(*half(0xc2)==305);
    check(state[0xc6]==4 && state[0xc7]==4 && state[0xc8]==4);
    check(state[0xca]==1); check(*half(0x3e)==1 && *half(0x40)==0);
    check(*half(0x42+6)==1 && *half(0x82+6)==0 && *half(0x42+4)==0);
    Taku_Camp_What_WINLOSE(0);
    check(*half(0xc2)==205); check(state[0xca]==2);
    check(*half(0x3e)==1 && *half(0x40)==1);
    check(*half(0x42+6)==1 && *half(0x82+6)==1 && *half(0x82+8)==0);
    *half(0x40)=9999; *half(0x82+6)=9999; state[0xca]=5;
    state[1]=state[2]=1; Taku_Camp_What_WINLOSE(0);
    check(*half(0xc2)==0 && state[0xca]==5); check(*half(0x40)==9999 && *half(0x82+6)==9999);
    init(11,31); state[3+11]=3; Taku_Camp_What_WINLOSE(1);
    check(*half(0xc2)==0); state[0xc9]=1; Taku_Camp_What_WINLOSE(1);
    check(*half(0xc2)==313); Taku_Camp_What_WINLOSE(0); check(*half(0xc2)==213);
    check(*half(0x42+62)==2 && *half(0x82+62)==1);
    state[0]=1; Taku_Camp_What_WINLOSE(0); check(*half(0xc2)==0);
    init(11,0); Taku_Camp_What_WINLOSE(1); check(*half(0xc2)==312);
    Taku_Camp_What_WINLOSE(0); check(*half(0xc2)==212);
    init(2,9); state[3+2]=3; Taku_Camp_What_WINLOSE(1); check(*half(0xc2)==0);
    /* Retail uses lb for seen/streak, lh for wins, and treats even a
       negative nonzero winner argument as the victory branch. */
    init(2,9); state[3+2]=0xff; state[0xca]=0xfe;
    *half(0x3e)=-2; *half(0x42+18)=-2;
    Taku_Camp_What_WINLOSE(-1);
    check(*half(0xc2)==303 && state[0xca]==0xff);
    check(*half(0x3e)==-1 && *half(0x42+18)==-1 && *half(0x40)==0);
    check(dotr_campaign_work[0]==0x71 && dotr_campaign_work[0xffff]==0x8a);
    return campaign_score_result();
}
