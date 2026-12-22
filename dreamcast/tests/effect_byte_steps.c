/* Link the actual resident helpers, through the same imports as an overlay. */
#include "common.h"

static volatile unsigned failures, cases;

/* A debugger can stop here to inspect a freestanding SH-4 run. */
__attribute__((noinline)) int dotr_byte_steps_result(void) {
    return failures != 0;
}

int main(void) {
    static const s32 steps[] = {-1, 0, 1, 4, 8, 16, 255, 256, 257};
    static const u8 points[] = {0, 1, 4, 8, 15, 16, 17, 31, 32, 127, 239, 254, 255};
    for (unsigned s = 0; s < sizeof(steps)/sizeof(*steps); ++s) {
        unsigned step = (u8)steps[s];
        for (unsigned v = 0; v < sizeof(points); ++v) {
            for (unsigned t = 0; t < sizeof(points); ++t) {
                unsigned start = points[v], target = points[t];
                u8 inc = start, dec = start;
                int inc_ret = func_001032C0(&inc, target, steps[s]);
                int dec_ret = func_00103470(&dec, target, steps[s]);
                /* Retail sets v0=1 on a full step, including equality. */
                int inc_full = start + step <= target;
                int dec_full = start >= target + step;
                failures += inc_ret != inc_full || inc != (inc_full ? start + step : target);
                failures += dec_ret != dec_full || dec != (dec_full ? start - step : target);
                cases += 2;
            }
        }
    }
    return dotr_byte_steps_result();
}
