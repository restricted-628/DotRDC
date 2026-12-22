/* Test the real overlay import against the retail three-byte store contract. */
#include "common.h"

static volatile unsigned cases, failures;

__attribute__((noinline)) int dotr_rgb_result(void) {
    return failures != 0;
}

int main(void) {
    u8 packet[16];
    for (unsigned offset = 1; offset <= 8; ++offset) {
        for (s32 i = 0; i < 256; ++i) {
            s32 r = i + 0x10000;
            s32 g = (3 * i + 1) - 0x400;
            s32 b = i ^ 0xa5;
            for (unsigned j = 0; j < sizeof(packet); ++j)
                packet[j] = (u8)(i + 17 * j);

            DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)
            int result = func_001076F0(packet + offset, r, g, b);

            unsigned bad = result != 0;
            for (unsigned j = 0; j < sizeof(packet); ++j) {
                u8 expected = (u8)(i + 17 * j);
                if (j == offset) expected = (u8)r;
                if (j == offset + 1) expected = (u8)g;
                if (j == offset + 2) expected = (u8)b;
                bad |= packet[j] != expected;
            }
            failures += bad;
            ++cases;
        }
    }
    return dotr_rgb_result();
}
