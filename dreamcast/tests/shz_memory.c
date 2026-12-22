/* Exercise the C ABI, not SH4ZAM macros. The source of truth for each
 * byte is its index before the operation, not another libc call. */
#include <stdint.h>
#include <string.h>
#include "effect_packet_move.h"

static _Alignas(32) unsigned char arena[1152], original[1152];
volatile unsigned checks, failures;

__attribute__((noinline)) int memory_result(void) { return failures != 0; }

static void exercise(unsigned src, unsigned dst, unsigned n, unsigned op) {
    for (unsigned i = 0; i < sizeof arena; ++i)
        arena[i] = original[i] = (i * 179u) ^ (i >> 3);
    void *to = arena + dst, *result = to;
    switch (op) {
        case 0: result = memcpy(to, original + src, n); break;
        case 1: result = memset(to, -237, n); break;
        case 2: result = memmove(to, arena + src, n); break;
        case 3: dotr_packet_move(to, arena + src, n); break;
    }
    unsigned bad = result != to;
    for (unsigned i = 0; i < sizeof arena; ++i) {
        unsigned char want = original[i];
        if (i >= dst && i - dst < n)
            want = op == 1 ? (unsigned char)-237 : original[src + (i - dst)];
        bad |= want != arena[i];
    }
    failures += bad;
    ++checks;
}

int main(void) {
    static const unsigned lengths[] = {
        0, 1, 3, 4, 7, 8, 15, 16, 31, 32, 33, 63, 64, 95, 96, 127,
        128, 160, 224, 255, 256, 257, 288, 511, 512, 1024
    };
    for (unsigned i = 0; i < sizeof lengths / sizeof *lengths; ++i) {
        for (unsigned j = 0; j <= 32; ++j) {
            exercise(32 + (j & 7), 64 + j, lengths[i], 0);
            exercise(32, 64 + j, lengths[i], 1);
            exercise(32, 32 + j, lengths[i], 2);
            exercise(32 + j, 32, lengths[i], 2);
        }
        exercise(32, 64, lengths[i], 3);
        exercise(64, 32, lengths[i], 3);
    }
    return memory_result();
}
