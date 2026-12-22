/* Full disc only. Resolve decoder.o's two setup calls before archive
 * extraction so libADX's general tables stay out of this executable.
 * All ACX members are checked at build time. Keep rejecting unexpected
 * runtime headers; never decode a different profile using this pair. */
#include <stdint.h>

int media_adx_rounded_coefficients(unsigned rate, unsigned cutoff, int16_t q12[2]) {
    if (!q12 || rate != 24000 || cutoff != 500) return -1;
    q12[0] = 6687;
    q12[1] = -2729;
    return 0;
}

/* decoder.o calls the non-rounded setup only above 44100 Hz. */
int media_adx_coefficients(unsigned rate, unsigned cutoff, int16_t q12[2]) {
    (void)rate;
    (void)cutoff;
    (void)q12;
    return -1;
}
