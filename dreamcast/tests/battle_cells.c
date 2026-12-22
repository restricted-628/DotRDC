/* Compare all clock fields, including inactive particles and loop edges.
 * Legacy packets are an oracle only; the native functions take no packet. */
#include "../../src/effect_lib/lk.c"

volatile unsigned cases, failures;
int func_0019A5C8(void) { ++failures; return 0; }
#define CHECK(expr) do { ++cases; if (!(expr)) ++failures; } while (0)

__attribute__((noinline)) int cell_result(void) { return failures!=0; }
int main(void) {
    volatile unsigned char rate=0;
    for (int age=-32768; age<=32767; ++age)
        CHECK(dotr_line_cell_due(age,rate)==(age==0));
    for (int period=1; period<=255; ++period) {
        rate=period;
        for (int age=0, next=0; age<=256; ++age) {
            CHECK(dotr_line_cell_due(age,rate)==(age==next));
            CHECK(dotr_line_cell_due(-age,rate)==(age==next));
            if(age==next) next+=period;
        }
    }
    u32 packet[64]={0};
    static const int flags[]={1,0x80001,0x481,0x81,0x40080001,0x81083};
    for (unsigned n=0; n<6; ++n) {
        Anim_00104DC0 a={.flags=flags[n],.r.i={0,0,32,32,176,32,128,64},
                         .last=1,.delay=3,.loopLength=2,.loop=n%2 ? 999 : 0};
        Anim_00104DC0 b=a;
        State_00105260 p={.flags=flags[n],.delay=2,.end=7,.rewind=8,
                          .uv.fixed={0,0,16,16,128,64,128,128}};
        State_00105260 q=p;
        for (unsigned frame=0; frame<96; ++frame) {
            LkAssignUVST(packet,&a);
            CHECK(dotr_effect_step_cell(&b) && !__builtin_memcmp(&a,&b,sizeof(a)));
            for (unsigned i=0; i<16; ++i) {
                LkAssignUVST3(packet,&p,i);
                CHECK(dotr_effect_step_particle(&q,i) && !__builtin_memcmp(&p,&q,sizeof(p)));
            }
        }
        p.flags|=4;
        q=p;
        CHECK(!dotr_effect_step_particle(&p,0) && !__builtin_memcmp(&p,&q,sizeof(p)));
        CHECK(!dotr_effect_step_particle(&p,16));
        a.r.i.h=0;
        CHECK(!dotr_effect_step_cell(&a));
    }
    return cell_result();
}
