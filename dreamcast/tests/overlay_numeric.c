#include "common.h"

static volatile unsigned cases, failures;
__attribute__((noinline)) int dotr_numeric_result(void) { return failures != 0; }

int main(void) {
    static const struct { u32 bits; s32 word; } conversions[] = {
        {0,0}, {0x80000000,0}, {1,0}, {0xbf7fffff,0}, {0xbfc00000,-1},
        {0x46ffff00,32767}, {0x47000000,32768}, {0xc7000100,-32769},
        {0x4effffff,2147483520}, {0x4f000000,2147483647},
        {0xcf000000,(-2147483647-1)}, {0xcf000001,(-2147483647-1)}
    };
    static const s64 axes[] = {0,1,2,-1,65536,65537,0x100000000LL,0x100000001LL};
    for (unsigned i=0; i<sizeof(conversions)/sizeof(conversions[0]); ++i) {
        f32 x;
        __builtin_memcpy(&x,&conversions[i].bits,sizeof(x));
        s32 v=func_001A22C0(x);
        failures += v!=conversions[i].word;
        failures += (u16)v!=(u16)conversions[i].word;
        ++cases;
    }
    /* Compare both native imports to integer significand arithmetic, including
     * both signs of subnormals, infinities, signaling and quiet NaNs. */
    static const u32 fractions[] = {0, 1, 0x3fffff, 0x400000, 0x7fffff};
    for (u32 se=0; se<512; ++se) {
        int e = (int)(se & 255) - 127;
        for (u32 j=0; j<sizeof(fractions)/sizeof(fractions[0]); ++j) {
            u32 bits = (se << 23) | fractions[j];
            u32 sig = 0x800000u | fractions[j];
            u32 mag = e < 0 ? 0 : e > 31 ? 0xffffffffu :
                      e >= 23 ? sig << (e - 23) : sig >> (23 - e);
            u32 signed_word = se >> 8 ? (e >= 31 ? 0x80000000u : 0u - mag) :
                                        (e >= 31 ? 0x7fffffffu : mag);
            f32 x;
            __builtin_memcpy(&x, &bits, sizeof(x));
            failures += (u32)func_001A22C0(x) != signed_word;
            failures += (u32)func_001A23B0(x) != (se >> 8 ? 0u : mag);
            ++cases;
        }
    }
    for (unsigned i=0; i<sizeof(axes)/sizeof(axes[0]); ++i) {
        struct { u32 left; f32 vertex[4][4]; u32 right; } q;
        q.left=0x12345678; q.right=0xfedcba98;
        for(unsigned v=0; v<4; ++v)
            for(unsigned k=0; k<4; ++k) q.vertex[v][k]=(f32)(v*4+k);
        failures += func_00107070(q.vertex,axes[i],-1.5f)!=0;
        unsigned changed=i==0 ? 0 : i==1||i==5||i==7 ? 1 : 2;
        for(unsigned v=0; v<4; ++v) for(unsigned k=0; k<4; ++k)
            failures += q.vertex[v][k]!=(f32)(v*4+k)-(k==changed ? 1.5f : 0.0f);
        failures += q.left!=0x12345678 || q.right!=0xfedcba98;
        ++cases;
    }
    /* Above INT_MAX the spacing is 256. Check every remainder for
     * both tie parities, including a carry into the next exponent. */
    static const u32 base[] = {0x80000000u, 0x80000100u, 0xfffffe00u, 0xffffff00u};
    for (unsigned i=0; i<4; ++i) {
        for (unsigned low=0; low<256; ++low) {
            u32 rounded = (base[i] >> 8) + (low>128 || (low==128 && (base[i]&256)));
            float expected = (float)(int)rounded * 256.0f;
            failures += dotr_u32_float(base[i] + low) != expected;
            ++cases;
        }
    }
    failures += dotr_u32_float(0x7fffffffu) != 0x1p31f;
    failures += dotr_u32_float(0x01000001u) != 0x1p24f;
    cases += 2;
    return dotr_numeric_result();
}
