/* Exercise the rules' own completion and module-bookkeeping code.
 * Renderer handles and unit deletion are observed at the interface. */
#include "common.h"
static volatile unsigned cases, failures;
static int busy, load, watch_id, load_calls, visits, removed;
static s32 sequence[22];
static void check(int ok) { ++cases; failures+=!ok; }
s32 SzEffect_IsUse(s32 handle) {
    ++visits; return handle==busy;
}
int Ta_DelUnit(int side,int id) {
    if(removed<22) sequence[removed]=side*11+id;
    ++removed;return 1;
}
s32 SzEffect_LoadModule(s32 kind,s32 card,s32 mode,void *unused) {
    ++load_calls; failures+=kind!=0 || card!=watch_id || mode!=0 || unused!=0;
    return load;
}
__attribute__((noinline)) int dotr_rule_result(void) { return failures!=0; }
int main(void) {
    union {u32 align; u8 b[256];} state;
    u32 request[4]={0,0,0,0};
    int masks[]={0,1,0x200000,0x024810,0x3fffff};
    __builtin_memset(&state,0,sizeof(state));
    state.b[0xd4]=3;state.b[6]=2;state.b[7]=6;state.b[8]=11;
    for(int k=0;k<5;++k) for(int i=0;i<4;++i) {
        int expected=0,ordered=1;
        request[2]=masks[k];busy=i<3?state.b[6+i]:-1;removed=visits=0;
        check(Ta_IsFinishDestEfc(request,&state)==(i==3));
        check(visits==(i==3?3:i+1));
        if(i==3) for(int slot=0;slot<22;++slot) if(request[2]&(1u<<(21-slot))) {
            ordered &= sequence[expected++]==slot;
        }
        check(ordered && removed==expected);
    }
    __builtin_memset(&state,0xa5,sizeof(state));
    /* Start with flag + high control bits, count=0. Preserve those bits. */
    state.b[0x80]=0xc1;
    for(int i=0;i<8;++i) {
        watch_id=300+i;load=i%2;load_calls=0;
        check(TaEffect_LoadModule(&state,watch_id)==(load?1:-1));
        check(load_calls==1 && state.b[0x80]==(0xc1|(((i+1)/2)<<1)));
        u16 value;
        __builtin_memcpy(&value,state.b+0x82+(i/2)*2,2);
        check(value==(load?watch_id:0xa5a5));
    }
    return dotr_rule_result();
}
