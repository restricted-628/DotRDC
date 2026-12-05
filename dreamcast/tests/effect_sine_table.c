#include "common.h"

static volatile unsigned failures, cases;

static u32 float_word(f32 value) {
    u32 bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

__attribute__((noinline)) int dotr_sine_result(void) {
    return failures != 0;
}

int main(void) {
    static const unsigned modes[] = {0x40000, 0x40001, 0, 1};
    const unsigned state_mask = 0x003c0f83;
    const unsigned saved = __builtin_sh_get_fpscr();

    for (unsigned mode = 0; mode < sizeof(modes) / sizeof(modes[0]); ++mode) {
        f32 expected[91];
        __builtin_sh_set_fpscr(modes[mode]);
        for (s16 i = 0; i < 91; ++i)
            expected[i] = func_001A6A88((0x1.921fb6p+1f * (f32)i) / 180.0f);

        for (unsigned offset = 0; offset < 8; ++offset) {
            _Alignas(16) u8 guard[380];
            u8 *base = guard + 4 + offset;
            __builtin_memset(guard, 0xa5, sizeof(guard));
            dotr_init_sine_storage(base);
            failures += (__builtin_sh_get_fpscr() & state_mask) != modes[mode];
            for (unsigned i = 0; i < sizeof(guard); ++i) {
                if (i < 4 + offset || i >= 4 + offset + sizeof(expected))
                    failures += guard[i] != 0xa5;
            }
            for (unsigned i = 0; i < 91; ++i) {
                f32 value;
                __builtin_memcpy(&value, base + i * sizeof(value), sizeof(value));
                failures += float_word(value) != float_word(expected[i]);
            }

            for (int angle = -720; angle <= 720; ++angle) {
                const int d = (angle % 360 + 360) % 360;
                int sine_index = d % 180;
                if (sine_index > 90)
                    sine_index = 180 - sine_index;
                int cosine_index = d % 180 - 90;
                if (cosine_index < 0)
                    cosine_index = -cosine_index;
                const f32 sine = d >= 180 ? -expected[sine_index] : expected[sine_index];
                const f32 cosine = d >= 90 && d < 270 ? -expected[cosine_index] : expected[cosine_index];
                failures += float_word(dotr_table_angle32(base, angle, 0)) != float_word(sine);
                failures += float_word(dotr_table_angle32(base, angle, 1)) != float_word(cosine);
            }
            ++cases;
        }
    }
    __builtin_sh_set_fpscr(saved);
    return dotr_sine_result();
}
