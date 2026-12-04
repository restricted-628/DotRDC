#include "common.h"

static volatile unsigned cases, failures;
static unsigned calls;
static int levels[2];
void SzEffect_SetBlackOutForBattle(s32 value) {
    if (calls < 2) levels[calls] = value;
    ++calls;
}
__attribute__((noinline)) int dotr_blackout_result(void) { return failures != 0; }
int main(void) {
    for (unsigned offset=0; offset<4; ++offset)
        for (unsigned gap=0; gap<8; ++gap)
            for (int step=-8; step<24; ++step) {
                _Alignas(4) u8 storage[8];
                u16 first = 65532, second = (u16)(first+gap);
                int expected[2], count=0;
                __builtin_memcpy(storage+offset,&first,2);
                __builtin_memcpy(storage+offset+2,&second,2);
                if (step>=0 && step<5) expected[count++] = 112-16*step;
                int since_second = step-(int)gap;
                if (since_second>=0 && since_second<5)
                    expected[count++] = 64+16*since_second;
                calls=0;
                dotr_blackout_frame16(storage+offset, (u16)(first+step));
                failures += calls != (unsigned)count;
                for (int i=0; i<count; ++i) failures += levels[i]!=expected[i];
                ++cases;
            }
    return dotr_blackout_result();
}
