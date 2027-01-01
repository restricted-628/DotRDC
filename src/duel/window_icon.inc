extern u16 D_00318118;
#include "dreamcast/duel_window_icon.h"

int dotr_duel_window_icon_capture(dotr_duel_window_icon_t *out, const void *record,
                                    int x, int y, uint32_t depth, bool shrink,
                                    bool flip_x, bool flip_y, bool bright, uint8_t opacity) {
    if (!out || !record || opacity > 128 || depth > 0xFFFFFFu)
        return -1;
    u16 src[5];
    __builtin_memcpy(src, record, sizeof(src));
    const unsigned slot = src[0] & 0xffu;
    if (slot < 6 || slot > 7 || src[1] > 256 || src[2] > 256 || src[3] > 256 || src[4] > 256 ||
        x < -4096 || x > 4096 || y < -4096 || y > 4096)
        return -1;
    int width = Abs(src[3] - src[1]);
    int height = Abs(src[4] - src[2]);
    if (shrink) {
        width = (width * 3) >> 2;
        height = (height * 3) >> 2;
    }
    *out = (dotr_duel_window_icon_t) {
        .x = x - 0x6C0, .y = y - 0x720, .width = width, .height = height,
        .u0 = flip_x ? AtLeast0(src[3] * 16 - 8) : src[1] * 16 + 8,
        .u1 = flip_x ? AtLeast0(src[1] * 16 - 8) : src[3] * 16 + 8,
        .v0 = flip_y ? AtLeast0(src[4] * 16 - 8) : src[2] * 16 + 8,
        .v1 = flip_y ? AtLeast0(src[2] * 16 - 8) : src[4] * 16 + 8,
        .depth = depth, .slot = slot,
        .intensity = SzDuel_WindowIntensity(bright), .opacity = opacity,
    };
    return 0;
}
