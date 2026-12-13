/* Exercise the real registry representation and compare the whole table to
 * the original group-dependent FreeRequest sequence. No GPU/device calls. */
#include "../../src/system/sztext.c"
static unsigned groups, queries;
static u8 expected[sizeof(item_storage)];
volatile unsigned checks,failures;
static unsigned freed;
#define CHECK(test) do { ++checks; if(!(test)) ++failures; } while(0)
void SzMem_Free(s32 p) {
    CHECK(p == 0x1000);
    ++freed;
}

static void practice_pictures(void) {
    Slot_002029B0 *slots = ITEM_VIEW(Slot_002029B0);
    const int keys[][2] = {
        {0,0}, {0,1}, {0,5}, {0,6}, {0,0x80}, {1,800}, {2,0}, {2,1}, {7,4}, {8,3},
        {0,2}, {2,2}, {3,6}, {0,3}, {0,4}, {4,5}, {9,1}
    };
    __builtin_memset(item_storage,0,sizeof item_storage);
    for(unsigned i=0;i<sizeof keys/sizeof keys[0];i++)
        slots[i]=(Slot_002029B0){.data=0x1000+i*32,.category=keys[i][0],.id=keys[i][1]};
    item_pack[4]=item_pack[5]=1;
    pack_backing[0].data=0x1000;
    pack_backing[0].owned=1;
    pack_backing[0].refs=2;
    __builtin_memcpy(expected,item_storage,sizeof expected);
    for(unsigned i=0;i<=10;i++) {
        item_pending[i]=1;
        CHECK(dotr_text_prepare_native_practice()==-EAGAIN);
        CHECK(!__builtin_memcmp(expected,item_storage,sizeof expected));
        CHECK(!freed && pack_backing[0].refs==2);
        item_pending[i]=0;
    }
    item_pending[16]=1; /* unrelated pending title record */
    CHECK(!dotr_text_prepare_native_practice());
    for(unsigned i=0;i<10;i++) CHECK(!slots[i].data);
    CHECK(!__builtin_memcmp(expected+10*sizeof *slots,slots+10,sizeof expected-10*sizeof *slots));
    CHECK(!dotr_text_prepare_native_practice());
    CHECK(freed==1 && !pack_backing[0].refs && !item_pack[4] && !item_pack[5]);
    item_pending[16]=0;
}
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
    practice_pictures();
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
