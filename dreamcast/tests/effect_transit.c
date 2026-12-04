#include "common.h"
static volatile unsigned cases, failures;
__attribute__((noinline)) int dotr_transit_result(void) { return failures!=0; }
int main(void) {
    const int steps[]={-2,0,1,2};
    for (unsigned misalign=0; misalign<4; ++misalign)
        for (int overlap=-1; overlap<=1; ++overlap)
            for (int k=0; k<4; ++k) {
                _Alignas(4) u8 storage[28],expected[28];
                f32 words[]={-12,20,0,8,-24};
                int dst=1, src=dst+overlap;
                __builtin_memset(storage,0xad,sizeof(storage));
                __builtin_memcpy(storage+misalign,words,sizeof(words));
                __builtin_memcpy(expected,storage,sizeof(storage));
                f32 snapshot[3];
                __builtin_memcpy(snapshot,words+src,sizeof(snapshot));
                for (int i=0;i<3;++i) {
                    if (steps[k]) words[dst+i]+=(snapshot[i]-words[dst+i])/steps[k];
                    else words[dst+i]=words[src+i];
                }
                __builtin_memcpy(expected+misalign,words,sizeof(words));
                LkOBJ_TransitVector(storage+misalign+4*dst,storage+misalign+4*src,steps[k]);
                failures += __builtin_memcmp(expected,storage,sizeof(storage))!=0;
                ++cases;
            }
    return dotr_transit_result();
}
