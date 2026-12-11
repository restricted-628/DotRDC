/* Exercise the real registry representation and compare the whole table to
 * the original group-dependent FreeRequest sequence. No GPU/device calls. */
#include "../../src/system/sztext.c"
static unsigned groups, queries;
static u8 expected[sizeof(item_storage)];
volatile unsigned checks,failures;
s32 SzEffect_IsUse2(s32 kind,s32 card) {
    if((unsigned)kind>2 || card!=-1){++failures;return 0;}
    queries++;return groups>>(2*kind)&3;
}
__attribute__((noinline)) void texture_result(void) { __asm__ volatile(""); }
static void seed(void) {
    Entry_00202D60 *p=ITEM_VIEW(Entry_00202D60);
    for(unsigned i=0;i<1024;i++) {
        p[i]=(Entry_00202D60){.data=i%7?1234:0,.id=(s16)i,.category=(int)(i%17)-3,
            .flags=(s16)(i%3),.active=(i%5)?-1:0,.unknown=0x12345678};
    }
}
int main(void) {
    for(groups=0;groups<64;groups++){
        seed();
        if(!groups) SzText_FreeRequest(4,-1);
        if(!(groups&15)){SzText_FreeRequest(5,-1);SzText_FreeRequest(8,-1);}
        if(!(groups&60)) SzText_FreeRequest(6,-1);
        __builtin_memcpy(expected,item_storage,sizeof(expected));
        seed();queries=0;dotr_text_finish_effect_requests();
        ++checks;if(queries!=3)++failures;
        ++checks;if(__builtin_memcmp(expected,item_storage,sizeof(expected)))++failures;
    }
    texture_result();return !!failures;
}
