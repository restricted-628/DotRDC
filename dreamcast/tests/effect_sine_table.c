#include "common.h"
static volatile unsigned failures, cases;
static int calls;
/* Record the exact input schedule without substituting a new game sine. */
f32 func_001A6A88(f32 x) {
    float expected = ((float)calls * 0x1.921fb6p+1f) / 180.0f;
    failures += x != expected;
    return (float)calls++ + 0.25f;
}
__attribute__((noinline)) int dotr_sine_result(void) { return failures!=0; }
int main(void) {
    for (int offset=0; offset<8; ++offset) {
        _Alignas(16) u8 guard[380];
        u8 *base = guard+4+offset;
        __builtin_memset(guard, 0xa5, sizeof(guard));
        calls=0;
        dotr_init_sine_storage(base);
        failures += calls!=91;
        for(unsigned i=0; i<sizeof(guard); ++i)
            if (i<4u+offset || i>=368u+offset) failures += guard[i]!=0xa5;
        for (int i=0; i<=90; ++i) {
            f32 x;
            __builtin_memcpy(&x, base+4*i, 4);
            failures += x != (f32)i+0.25f;
        }
        for (int angle=-720; angle<=720; ++angle) for(int cosine=0; cosine<=1; ++cosine) {
            int d=(angle%360+360)%360, neg, index;
            if (!cosine) { index=d%180; if(index>90) index=180-index; neg=d>=180; }
            else { index=d%180-90; if(index<0) index=-index; neg=d>=90 && d<270; }
            f32 required=(f32)index+0.25f;
            failures += dotr_table_angle32(base,angle,cosine)!=(neg?-required:required);
        }
        ++cases;
    }
    return dotr_sine_result();
}
