/* Exercise the actual b847 callback and history writer with two tagged joints.
 * Inspect the original scene offsets independently of the callback's C views. */
#include "common.h"

extern s32 func_01E04A90_b847(void *, void *);
static _Alignas(16) u8 scene[0xd670], slot[0x70];
static int frame, reads, checks, failures, first_bad;
#define HALF(area, off) (*(s16 *)((area) + (off)))

static void check(int ok) {
    ++checks;
    if (!ok && !failures++) first_bad = checks;
}

s32 SzEffect_GetFrom(void) { return 9; }
s32 SzEffect_GetRef2(s32 id, s32 ref, void *out) {
    Vec4f *p = out;
    check(id == 9 && (ref == 2 || ref == 7));
    ++reads;
    f32 v = 1024 * ref + 4 * frame;
    *p = (Vec4f){v, -v, v+1, -999};
    return 1;
}

__attribute__((noinline)) int trail_result(void) { return failures; }
int main(void) {
    HALF(scene, 0xd666) = 2;
    HALF(scene, 0xd668) = 7;
    HALF(slot, 0x58) = 1;
    scene[0xcb6f] = 0x5a;
    scene[0xd070] = 0xa5;
    for (int lane = 0; lane < 2; ++lane)
        for (int i = 0; i < 40; ++i)
            ((Vec4f *)(scene + 0xcb70 + 0x280 * lane))[i].w = 60*lane+i;
    for (frame = 0; frame <= 43; ++frame) {
        check(func_01E04A90_b847(scene, slot) == 0);
        check(reads == 2 * frame + 4);
        check(HALF(slot, 6) == 0x26 && HALF(slot, 0x54) == frame+1 && HALF(slot, 0x58) == 2);
        check(slot[0x60] == 255 && slot[0x61] == 255 && slot[0x62] == 16 && slot[0x63] == 192);
        for (int lane = 0; lane < 2; ++lane) {
            Vec4f *history = (Vec4f *)(scene+0xcb70+0x280*lane);
            for (int i = 0; i < 40; ++i) {
                f32 v = (lane ? 7 : 2)*1024 + (frame > i ? frame-i : 0)*4;
                check(history[i].x == v && history[i].y == -v && history[i].z == v+1);
                check(history[i].w == 60*lane+i);
            }
        }
        check(scene[0xcb6f] == 0x5a && scene[0xd070] == 0xa5);
    }
    return trail_result();
}
