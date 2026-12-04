#include "common.h"

static unsigned volatile cases, failures;
static unsigned src_calls, dst_calls;
static void *dst(void *p) { ++dst_calls; return p; }
static s32 word(void *p) { ++src_calls; return (s32)p; }
static void *ptr(void *p) { ++src_calls; return p; }
__attribute__((noinline)) int dotr_vector_result(void) { return failures != 0; }
int main(void) {
    for (int op=0; op<2; ++op) for (int repr=0; repr<3; ++repr)
    for (int from=0; from<=4; ++from) for (int to=0; to<=4; ++to) {
        f32 values[8]={2,-3,4,1,5,-2,1,7}, expected[8];
        __builtin_memcpy(expected, values, sizeof(values));
        /* Loads of later source lanes see stores to earlier destination lanes. */
        for (int k=0; k<3; ++k) {
            if (op) expected[to+k] *= expected[from+k];
            else expected[to+k] += expected[from+k];
        }
        src_calls=dst_calls=0;
        if (op) {
            if (repr==0) func_001036A0(dst(values+to),ptr(values+from));
            if (repr==1) func_001036A0(dst(values+to),word(values+from));
            if (repr==2) func_001036A0(dst(values+to),(u32)word(values+from));
        } else {
            if (repr==0) func_00103620(dst(values+to),ptr(values+from));
            if (repr==1) func_00103620(dst(values+to),word(values+from));
            if (repr==2) func_00103620(dst(values+to),(u32)word(values+from));
        }
        ++cases;
        failures += src_calls!=1 || dst_calls!=1 || __builtin_memcmp(values,expected,sizeof(values))!=0;
    }
    for (unsigned offset=0; offset<4; ++offset) for (int mask=0; mask<8; ++mask) {
        u8 record[24], before[24];
        f32 xyz[3];
        __builtin_memset(record, 0xa7, sizeof(record));
        for (int k=0; k<3; ++k) xyz[k] = mask & (1 << k) ? 9.0f : 10.25f;
        __builtin_memcpy(record+4+offset,xyz,sizeof(xyz));
        __builtin_memcpy(before,record,sizeof(record));
        for (int k=0; k<3; ++k) xyz[k] = 10.0f;
        __builtin_memcpy(before+4+offset,xyz,sizeof(xyz));
        ++cases;
        failures += func_001033D0(record+4+offset,10.0f,1.0f) != mask
            || __builtin_memcmp(record,before,sizeof(record)) != 0
            || func_001033D0(record+4+offset,10.0f,1.0f) != 0;
    }
    return dotr_vector_result();
}
