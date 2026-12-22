#include "common.h"

static volatile unsigned cases, failures;
__attribute__((noinline)) int dotr_division_result(void) { return failures != 0; }

int main(void) {
    /* Check quotient/remainder identities without a second call to the
     * compiler division helper used by the native implementation. */
    static const volatile u64 a[] = {0, 1, 0xffffffffULL, 0x123456789ULL,
        0x7fffffffffffffffULL, 0x8000000000000000ULL, 0xf234567812345679ULL};
    static const volatile u64 b[] = {1, 17, 65537, 0x80000001ULL, 0xffffffffULL,
        0x100000003ULL, 0x1a0000000ULL, 0x7123456789101234ULL};
    for (unsigned i = 0; i < sizeof(a)/sizeof(a[0]); ++i)
        for (unsigned j = 0; j < sizeof(b)/sizeof(b[0]); ++j) {
            u64 n = a[i], d = b[j];
            s64 s = (s64)n, t = j & 1 ? -(s64)d : (s64)d;
            s64 q = dotr_s64_div(s, t);
            u64 mag = s < 0 ? 0 - n : n;
            u64 quotient = q < 0 ? 0 - (u64)q : (u64)q;
            failures += q && ((q < 0) != ((s < 0) != (t < 0)));
            failures += quotient > mag;
            failures += quotient * d > mag;
            failures += mag - quotient * d >= d;
            cases += 4;
        }
    return dotr_division_result();
}
