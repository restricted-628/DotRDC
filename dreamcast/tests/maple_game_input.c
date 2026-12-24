/* Exercise the real game input API with deterministic completed Maple samples. */
#include "common.h"
#include "dreamcast/pad.h"
#include "dreamcast/maple_controls.h"

static struct dotr_pad_sample input[2] = {
    {1, {1, 2, 3, 4}, 1}, {0x8000, {5, 6, 7, 8}, 0}
};
static unsigned present = 3;
volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) ++failures; } while (0)
int dotr_pad_sample(int port, struct dotr_pad_sample *s) {
    if (!(present & (1u << port))) return 0;
    *s = input[port];
    return 1;
}
static void tick(void) { SzPad_VSync(); SzPad_Act(); }
static void sample(unsigned buttons, unsigned expected) {
    input[0].buttons=buttons;
    tick();
    CHECK(SzPad_Check(0,1,0xffff)==expected);
}
static void board(void) {
    const unsigned l=DOTR_KEY_L, r=DOTR_KEY_R, start=DOTR_KEY_START;
    CHECK(dotr_board_context(0,100,0x18)==DOTR_PAD_BOARD);
    CHECK(dotr_board_context(1,101,0x18)==DOTR_PAD_BOARD);
    CHECK(dotr_board_context(0,101,0x18)==DOTR_PAD_PLAIN);
    CHECK(dotr_board_context(0,100,0x1d)==DOTR_PAD_PLAIN);
    for(int id=0;id<=36;++id) {
        CHECK(dotr_board_context(0,id,0x18)==DOTR_PAD_PLAIN);
        CHECK(dotr_maple_card_keys(12,id,1,1)==12);
    }
    for(int id=100;id<=101;++id) {
        CHECK(dotr_maple_card_keys(l,id,0,0)==8);
        CHECK(dotr_maple_card_keys(l,id,1,0)==4);
        CHECK(dotr_maple_card_keys(r,id,0,0)==2);
        CHECK(dotr_maple_card_keys(r,id,0,1)==1);
        CHECK(dotr_maple_card_keys(0x40|r|l,id,1,0)==0x46);
    }
    dotr_pad_select_context(0,DOTR_PAD_BOARD);
    sample(l|r,0);
    CHECK(SzPad_GetAnalogInfo(0,1)==input[0].axes[3] &&
          SzPad_GetAnalogInfo(0,2)==128 && SzPad_GetAnalogInfo(0,3)==128);
    input[0].buttons=l|r|DOTR_KEY_UP;
    SzPad_VSync();
    CHECK(dotr_pad_take_debug() && !dotr_pad_take_debug());
    SzPad_Act();
    CHECK(!SzPad_Check(0,1,0xffff) && !SzPad_Check(0,0,0xffff));
    sample(0,0);
    sample(l|r,0);
    sample(l|r|DOTR_KEY_X,0x600);
    CHECK(!dotr_pad_take_debug());
    sample(l|r|DOTR_KEY_X,0);
    sample(DOTR_KEY_X,0);
    sample(0,0);
    sample(l|r|DOTR_KEY_Y,1);
    sample(r,0);
    sample(0,0);
    CHECK(SzPad_GetAnalogInfo(0,1)==input[0].axes[1]);
    sample(start,start);
    sample(0,0);
    for(int side=0;side<2;++side) {
        unsigned first=side ? r : l;
        sample(first,0);
        sample(first,0);
        sample(0,first);
        sample(0,0);
        sample(first,0);
        sample(l|r,0);
        sample(first,0);
        sample(0,0);
        sample(first,0);
        sample(l|r,0);
        sample(l|r|start,0x100);
        CHECK(SzPad_Check(0,0,0xffff)==0x100);
        dotr_pad_select_context(0,DOTR_PAD_PLAIN);
        sample(l|r|start,0);
        sample(first,0);
        sample(0,0);
        sample(DOTR_KEY_B,DOTR_KEY_B);
        sample(0,0);
        dotr_pad_select_context(0,DOTR_PAD_BOARD);
    }
    sample(l|start,0);
    sample(l|r|start,0);
    sample(0,0);
    sample(l|r|start|DOTR_KEY_A,0);
    sample(0,0);
    sample(l,0);
    dotr_pad_select_context(0,DOTR_PAD_PLAIN);
    sample(l,0);
    sample(0,0);
    sample(l,l);
    dotr_pad_select_context(0,DOTR_PAD_BOARD);
    sample(l|start,0);
    sample(start,0);
    dotr_pad_select_context(0,DOTR_PAD_PLAIN);
    sample(0,0);
}
static void gallery(void) {
    const unsigned start=DOTR_KEY_START;
    CHECK(dotr_gallery_context(6,0,0)==DOTR_PAD_LIBRARY);
    CHECK(dotr_gallery_context(6,0,2)==DOTR_PAD_TRUNK);
    CHECK(dotr_gallery_context(6,0,5)==DOTR_PAD_DECK);
    CHECK(dotr_gallery_context(6,1,3)==DOTR_PAD_PLAIN);
    CHECK(dotr_gallery_context(6,0,9)==DOTR_PAD_PLAIN);
    CHECK(dotr_gallery_context(8,1,1)==DOTR_PAD_TRADE);
    CHECK(dotr_gallery_context(8,1,4)==DOTR_PAD_PLAIN);
    CHECK(dotr_gallery_context(1,0,3)==DOTR_PAD_PLAIN);
    sample(0,0);
    dotr_pad_select_context(0,DOTR_PAD_TRUNK);
    sample(start,0);
    CHECK(!dotr_pad_gallery_held(0));
    sample(start,0);
    sample(0,start);
    CHECK(SzPad_Check(0,0,0xffff)==start && !dotr_pad_gallery_held(0));
    sample(0,0);
    for(int i=0;i<12;++i) sample(start,0);
    CHECK(dotr_pad_gallery_held(0));
    sample(0,0);
    CHECK(!dotr_pad_gallery_held(0));
    const unsigned keys[]={4,8,0x1000,0x4000,0x80,0x10};
    const unsigned actions[]={1,2,0x101,0x102,0x200,0x400};
    for(int i=0;i<6;++i) {
        sample(start,0);
        sample(start|keys[i],actions[i]);
        CHECK(SzPad_Check(0,0,0xffff)==actions[i]);
        sample(start|keys[i],actions[i]);
        CHECK(!SzPad_Check(0,0,0xffff));
        sample(i&1 ? start : keys[i],0);
        sample(0,0);
        sample(keys[i],keys[i]);
        sample(0,0);
    }
    /* A held key must not leak into the modal it just opened. */
    sample(start|0x80,0x200);
    dotr_pad_select_context(0,DOTR_PAD_PLAIN);
    sample(start|0x80,0);
    sample(0x80,0);
    sample(0,0);
    sample(0x80,0x80);
    sample(0,0);
    dotr_pad_select_context(0,DOTR_PAD_DECK);
    sample(start|0x10,0);
    sample(0,0);
    sample(start|12,0);
    sample(start|4,0);
    sample(4,0);
    sample(0,0);
    sample(4,4);
    sample(start|4,0);
    sample(start,0);
    sample(0,0);
    sample(0x103,0x103); /* extended controller */
    sample(0,0);
    dotr_pad_select_context(0,DOTR_PAD_LIBRARY);
    sample(start|4,1);
    sample(start|0x1000,0);
    sample(0,0);
    dotr_pad_select_context(1,DOTR_PAD_TRADE);
    input[1].buttons=start;
    for(int i=0;i<15;++i) sample(0,0);
    CHECK(dotr_pad_gallery_held(1));
    input[1].buttons=0;
    sample(0,0);
    CHECK(!SzPad_Check(1,0,0xffff));
    input[1].buttons=start|0x10;
    sample(start|8,2);
    CHECK(SzPad_Check(1,1,0xffff)==0x400);
    input[1].buttons=0x8000;
    sample(0,0);
    dotr_pad_select_context(1,DOTR_PAD_PLAIN);
    sample(start,0);
    present=2; SzPad_Status(); tick();
    CHECK(!dotr_pad_gallery_held(0));
    present=3; input[0].buttons=0;
    for(int i=0;i<4;++i) { SzPad_Status(); sample(0,0); }
    dotr_pad_select_context(0,DOTR_PAD_PLAIN);
    sample(start,start);
    sample(0,0);
}
__attribute__((noinline)) void pad_result(void) { __asm__ volatile("" ::: "memory"); }

int main(void) {
    SzPad_Init();
    SzPad_SetParam(0, 2, 2);
    for (int i = 1; i <= 4; ++i) {
        SzPad_Status(); tick();
        CHECK(SzPad_IsAnalog(0) == (i >= 3));
        CHECK(SzPad_Check(0, 1, 0xffff) == (i == 4));
        CHECK(SzPad_Check(1, 1, 0xffff) == 0x8000 && !SzPad_IsAnalog(1));
    }
    CHECK(!SzPad_IsPress(0) && !SzPad_GetPressInfo(0, 11));
    for (int i = 0; i < 4; ++i) {
        CHECK(SzPad_GetAnalogInfo(0, i) == i + 1);
        CHECK(SzPad_GetAnalogInfo(1, i) == 128);
        SzPad_SetAnalogInfo(0, i, (s8)255);
        CHECK(SzPad_GetAnalogInfo(0, i) == 255);
    }
    input[0].buttons = 0x0040; SzPad_VSync();
    input[0].buttons = 0x0800; tick();
    CHECK(SzPad_Check(0, 0, 0xffff) == 0x0840 && SzPad_Check(0, 1, 0xffff) == 0x0840);
    for (int t = 0; t < 7; ++t) {
        tick();
        CHECK(!SzPad_Check(0, 0, 0xffff) && SzPad_Check(0, 1, 0xffff) == 0x800);
        CHECK(SzPad_Check(0, 2, 0x800) == (t >= 2 && !(t & 1) ? 0x800 : 0));
    }
    SzPad_ResetCounter(0, 0x800);
    CHECK(!SzPad_Check(0, 2, 0x800));
    for (int b = 0; b < 16; ++b) {
        input[0].buttons = 1u << b; tick();
        CHECK(SzPad_Check(0, 0, 0xffff) == (1 << b));
    }
    gallery();
    board();
    input[0].buttons=0x8000; /* restore the reconnect fixture */
    present = 2; SzPad_Status(); tick();
    CHECK(!SzPad_Check(0, 1, 0xffff) && SzPad_GetAnalogInfo(0, 3) == 128);
    CHECK(SzPad_Check(1, 1, 0xffff) == 0x8000);
    present = 3; input[0].analog = 0; SzPad_Status(); tick();
    CHECK(!SzPad_IsAnalog(0) && SzPad_Check(0, 0, 0xffff) == 0x8000);
    input[0].analog = 1; SzPad_Status(); tick();
    CHECK(!SzPad_Check(0, 1, 0xffff) && !SzPad_IsAnalog(0));
    SzPad_Term(); SzPad_Status(); tick();
    CHECK(!SzPad_Check(0, 1, 0xffff) && !SzPad_Check(1, 1, 0xffff));
    pad_result(); return 0;
}
