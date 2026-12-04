/* Native entry points for game calls, not the KOS C library's global RNG.
 * On the original disc these two RNG functions share the u64 at +0xa8
 * in the game's default newlib record. Its initial image contains one. */
#include "common.h"

/* Keep retail partition/tie ordering for the game without replacing KOS qsort
 * or linking the EE newlib's heap, memory intrinsics, or reentrancy state. */
#include "../game_qsort.inc"

static u64 game_rand_state = 1;

/* Game calls to 0x195070, including tanD_360_: EE SUBU leaves the sign
 * bit unchanged on INT_MIN. Don't invoke C abs/negation on that input. */
s32 func_00195070(s32 x) {
    return x < 0 ? (s32)(0u - (u32)x) : x;
}

void func_0019A5B0(s64 seed) {
    game_rand_state = (u32)seed;
}

s32 func_0019A5C8(void) {
    game_rand_state = game_rand_state * 0x5851f42d4c957f2dULL + 1;
    return (s32)((game_rand_state >> 32) & 0x7fffffff);
}

/* The EE helper clears a 32-bit byte count, with no access at zero. */
void func_00195108(void *dst, s32 count) {
    if(count != 0)
        __builtin_memset(dst,0,(u32)count);
}
