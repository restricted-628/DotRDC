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
    return dotr_numeric_result();
}
