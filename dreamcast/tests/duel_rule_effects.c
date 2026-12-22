/* Exercise the rules' own completion and module-bookkeeping code.
 * Renderer handles and unit deletion are observed at the interface. */
#include "common.h"
static volatile unsigned cases, failures;
static int busy, load, watch_id, load_calls, visits, removed;
static s32 sequence[22];
static void check(int ok) { ++cases; failures+=!ok; }
static u8 module_state;
static int starts;
u8 *SzEffect_GetModuleInfo(s32 kind, s32 card) {
    failures += kind != 0 || card != watch_id;
    return &module_state;
}
s32 SzEffect_Entry(s32 kind, s32 card, s32 mode, s32 from, s32 target) {
    static const int units[] = {0, 10, 0x100, 0x10a};
    static const int slots[] = {0, -1, 23, -1};
    if (starts >= 4) { ++failures; return -1; }
    failures += kind != 0 || card != watch_id || mode != (card == 0x25b) ||
                from != units[starts] || target != 0;
    return slots[starts++];
}

static void target_lists(void) {
    void (*const start[])(void *, void *, void *, s32) = {
        Ta_SetEffectDependOnFlagLst, Ta_SetEffectDependOnFlagLst2, Ta_SetEffectDependOnFlagLst3,
    };
    const int offsets[] = {2, 3, 1};
    for (int layout = 0; layout < 3; ++layout) {
        for (int status = 0; status < 3; ++status) {
            u32 source[4] = {0}, packet[4] = {0}, state[64] = {0};
            u8 *bytes = (u8 *)state;
            source[offsets[layout]] = (1u<<21) | (1u<<11) | (1u<<10) | 1u;
            watch_id = layout == 1 ? 0x25b : 612;
            module_state = status;
            starts = 0;
            bytes[6] = 7;
            bytes[0xd4] = 1;
            bytes[0x82] = (u8)watch_id;
            bytes[0x83] = watch_id >> 8;
            start[layout](source, state, packet, watch_id);
            check(starts == (status == 2 ? 4 : 0));
            check(bytes[0xd4] == (status == 2 ? 3 : 1));
            check(bytes[6] == 7);
            if (status == 2) {
                check(bytes[7] == 0 && bytes[8] == 23);
                check(state[9] == 0 && state[10] == 0x100);
            }
        }
    }
}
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
    target_lists();
    return dotr_rule_result();
}
