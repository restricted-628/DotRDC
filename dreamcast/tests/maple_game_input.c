/* Exercise the real game input API with deterministic completed Maple samples. */
#include "common.h"
#include "dreamcast/pad.h"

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
