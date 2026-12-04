#include "common.h"
static volatile unsigned failures,cases;
s32 *g_SDValue;
static s32 state[0x2200/4];
static void check(int truth) { failures+=!truth; ++cases; }
__attribute__((noinline)) int dotr_queue_result(void) {return failures!=0;}
int main(void) {
    u8 payload[28], got[28];
    for(int i=0;i<28;++i) payload[i]=(u8)(1+i*9);
    payload[11]=0;
    check(SD_iTransferSEGrpToIop(0,payload)==0);
    g_SDValue=state;
    state[0]=1; check(SD_iTransferSEGrpToIop(1,payload)==0);
    state[0]=0; state[1]=4; check(SD_iTransferSEGrpToIop(1,payload)==0);
    state[0]=1;
    for(int i=0;i<7;++i) check(SD_iTransferSEGrpToIop(i+17,payload)==1);
    check(SD_iTransferSEGrpToIop(99,payload)==0);
    int bad=0;
    for(int i=0;i<7;++i) {
        s32 cmd=-1;
        bad |= SD_FetchFromXferQueue(&cmd,got)!=1 || cmd!=17+i;
        for(int j=0;j<28;++j) bad |= got[j]!=(j<11 ? payload[j] : 0);
    }
    check(!bad);
    return dotr_queue_result();
}
