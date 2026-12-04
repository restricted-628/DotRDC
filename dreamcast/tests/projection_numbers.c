/* Call the old overlay spellings against the real resident definitions. */
#include "common.h"
#ifdef DOTR_NUMBERS_DISC
extern int printf(const char *,...);
#endif
static volatile unsigned cases, failures;
static volatile u32 mismatch[40][3];
static void check(u32 got,u32 want) {
    if(got!=want) {
        if(failures<40) {
            mismatch[failures][0]=cases;
            mismatch[failures][1]=got;
            mismatch[failures][2]=want;
        }
        ++failures;
    }
    ++cases;
}
__attribute__((noinline)) int dotr_numbers_result(void) { return failures != 0; }
int main(void) {
    static const struct { u64 n; u32 bits; } depth[] = {
#include "depth-cases.inc"
    };
    for(unsigned i=0;i<sizeof(depth)/sizeof(depth[0]);++i) {
        union { f32 f; u32 word; } got = {func_0017B340(depth[i].n)};
        check(got.word,depth[i].bits);
    }
    static const struct { float x,y; int angle; } directions[] = {
        {2,0,90},{0,2,180},{0,-2,0},{-2,0,270},
        {2,2,135},{-2,2,225},{-2,-2,-45},{2,-2,45}
    };
    for(unsigned i=0;i<sizeof(directions)/sizeof(directions[0]);++i) {
        float v[]={directions[i].x,directions[i].y};
        check(func_00103760(v),directions[i].angle);
    }
    Vec4f frame={128,64,16,8};
    check(func_00105C40(&frame),9);
#ifdef DOTR_NUMBERS_DISC
    printf("DOTR projection-numbers %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
#endif
    return dotr_numbers_result();
}
