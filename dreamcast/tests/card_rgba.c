#include "common.h"
static volatile unsigned cases,failures;
Unit duelUnits[3][11];
static CardRequest draw;
static void check(int ok) { ++cases; failures+=!ok; }
s8 SzModel_GetModelType(s32 index) { (void)index; ++failures; return -1; }
__attribute__((noinline)) int dotr_color_result(void) {return failures!=0;}
int main(void) {
    u8 bytes[6] = {0,0x12,0x83,0xde,0x47,0};
    __builtin_memset(&draw,0xa5,sizeof(draw));
    duelUnits[2][10].cardModel=&draw;
    check(func_001F5DE0(0x20a,DOTR_CARD_RGBA_ARG(bytes+1))==1);
    check(!__builtin_memcmp(&draw.color,bytes+1,4));
    check(((u8 *)&draw)[0x3f]==0xa5 && ((u8 *)&draw)[0x44]==0xa5);
    check(!func_001F5DE0(0x300,DOTR_CARD_RGBA_ARG(bytes)));
    check(!func_001F5DE0(0x20b,DOTR_CARD_RGBA_ARG(bytes)));
    check(!func_001F5DE0(0x100,DOTR_CARD_RGBA_ARG(bytes)));
    check(func_001F5DE0(0x20a,0) && !__builtin_memcmp(&draw.color,bytes+1,4));
    duelUnits[2][10].slot=11;
    check(!func_001F5DE0(0x20a,DOTR_CARD_RGBA_ARG(bytes)));
    return dotr_color_result();
}
