/* Exercise the real registry representation and compare the whole table to
 * the original group-dependent FreeRequest sequence. No GPU/device calls. */
#include "../../src/system/sztext.c"
static unsigned groups, queries;
static u8 expected[sizeof(item_storage)];
volatile unsigned checks,failures;
static unsigned freed;
static unsigned presets, deletions;
static u8 reset[84];
#define CHECK(test) do { ++checks; if(!(test)) ++failures; } while(0)
s32 SzModel_Preset(s32 slot, s32 kind, s32 model) {
    CHECK((unsigned)slot<84 && kind==-1 && model==999);
    if((unsigned)slot<84) ++reset[slot];
    ++presets;
    return 1;
}
s32 SzDuel_DelUnit(s32 side, s32 unit) {
    CHECK((unsigned)side<2 && unit>=1 && unit<=10);
    ++deletions;
    return 1;
}
void SzMem_Free(s32 p) {
    CHECK(p == 0x1000);
    ++freed;
}

#ifdef DOTR_NATIVE_TEXTURES
char *SzMem_StrDup(char *p) { CHECK(0); return NULL; }
static void battle_pictures(void) {
    /* Both game callers register the same eight borrowed effect IDs. */
    for(int round=0;round<2;round++) {
        for(int i=0;i<8;i++)
            CHECK(SzText_AddFile(5,i,NULL,0x1000+32*round+4*i));
        for(int i=0;i<8;i++)
            CHECK(SzText_LoadRequest(5,i)==0x1000+32*round+4*i);
        CHECK(SzText_FreeRequest(5,-1));
    }
    dotr_text_prepare_native_opening();
    CHECK(presets==32);
    CHECK(!dotr_text_prepare_native_gallery());
    CHECK(presets==114 && deletions==20);
    for(int i=0;i<8;i++)
        CHECK(SzText_LoadRequest(5,i)==0x1020+4*i);
    CHECK(SzText_Free(5,-1) && !freed);
}
#else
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
static void opening_pictures(void) {
    Slot_002029B0 *slots=ITEM_VIEW(Slot_002029B0);
    const int keys[][2]={
        {0,0},{0,1},{0,5},{0,6},{0,7},{0,8},{0,9},{0,0x10},
        {1,105},{2,0},{7,3},{8,5},{9,6},
        {0,2},{2,1},{2,10},{3,6},{4,1},{0,4}
    };
    __builtin_memset(item_storage,0,sizeof item_storage);
    for(unsigned i=0;i<sizeof keys/sizeof keys[0];++i)
        slots[i]=(Slot_002029B0){.data=0x1000+i*32,.category=keys[i][0],.id=keys[i][1]};
    item_pack[4]=item_pack[12]=1;
    pack_backing[0].refs=2;
    pack_backing[0].data=0x1000;
    pack_backing[0].owned=1;
    freed=0;
    __builtin_memcpy(expected,item_storage,sizeof expected);
    dotr_text_prepare_native_opening();
    CHECK(presets==32 && !deletions);
    for(unsigned i=0;i<84;++i)
        CHECK(reset[i]==(i<20 || i==32 || i==33 || i>=74));
    for(unsigned i=0;i<14;++i) {
        item_pending[i]=1;
        CHECK(dotr_text_retire_opening_pictures()==-EAGAIN);
        CHECK(!__builtin_memcmp(expected,item_storage,sizeof expected) && !freed);
        item_pending[i]=0;
    }
    item_pending[14]=1; /* the other player's portrait is not part of set 5 */
    CHECK(!dotr_text_retire_opening_pictures());
    for(unsigned i=0;i<13;i++) CHECK(!slots[i].data);
    CHECK(!__builtin_memcmp(expected+13*sizeof *slots,slots+13,sizeof expected-13*sizeof *slots));
    CHECK(!dotr_text_retire_opening_pictures() && freed==1 && !pack_backing[0].refs);
    CHECK(presets==32 && !deletions);
    item_pending[14]=0;
}

static void deck_pictures(void) {
    Slot_002029B0 *slots=ITEM_VIEW(Slot_002029B0);
    __builtin_memset(item_storage,0,sizeof item_storage);
    presets=0;
    for(unsigned i=0;i<3;++i)
        slots[i]=(Slot_002029B0){.data=1,.category=2,.id=i==2 ? 10 : i};
    slots[3]=(Slot_002029B0){.data=1,.category=0,.id=2};
    slots[4]=(Slot_002029B0){.data=1,.category=0,.id=0x20,.flag1=-1};
    __builtin_memcpy(expected,item_storage,sizeof expected);
    for(unsigned i=0;i<5;i++) {
        if(i==2) continue;
        item_pending[i]=1;
        CHECK(dotr_text_prepare_native_gallery()==-EAGAIN);
        CHECK(!__builtin_memcmp(expected,item_storage,sizeof expected) && !presets && !deletions);
        item_pending[i]=0;
    }
    CHECK(!dotr_text_prepare_native_gallery());
    CHECK(!slots[0].data && !slots[1].data && slots[2].data && slots[3].data);
    CHECK(presets==82 && deletions==20);
}
#endif

s32 SzEffect_IsUse2(s32 kind,s32 card) {
    if((unsigned)kind>2 || card!=-1){++failures;return 0;}
    queries++;return groups>>(2*kind)&3;
}
__attribute__((noinline)) void texture_result(void) { __asm__ volatile(""); }
static void seed(void) {
    Entry_00202D60 *p=ITEM_VIEW(Entry_00202D60);
    for(unsigned i=0;i<SZTEXT_SLOT_COUNT;i++) {
#ifdef DOTR_NATIVE_TEXTURES
        p[i]=(Entry_00202D60){.data=1234,.id=(s16)i,.category=5,.active=i&1?-1:0};
#else
        p[i]=(Entry_00202D60){.data=i%7?1234:0,.id=(s16)i,.category=(int)(i%17)-3,
            .flags=(s16)(i%3),.active=(i%5)?-1:0,.unknown=0x12345678};
#endif
    }
}
int main(void) {
#ifdef DOTR_NATIVE_TEXTURES
    battle_pictures();
    dotr_text_finish_effect_requests();
    CHECK(!queries);
#else
    practice_pictures();
    opening_pictures();
    deck_pictures();
#endif
    for(groups=0;groups<64;groups++){
        seed();
        if(!groups) SzText_FreeRequest(4,-1);
        if(!(groups&15)){SzText_FreeRequest(5,-1);SzText_FreeRequest(8,-1);}
        if(!(groups&60)) SzText_FreeRequest(6,-1);
        __builtin_memcpy(expected,item_storage,sizeof(expected));
        seed();queries=0;dotr_text_finish_effect_requests();
#ifdef DOTR_NATIVE_TEXTURES
        CHECK(queries==((groups&3)?1:2));
#else
        ++checks;if(queries!=3)++failures;
#endif
        ++checks;if(__builtin_memcmp(expected,item_storage,sizeof(expected)))++failures;
    }
    texture_result();return !!failures;
}
