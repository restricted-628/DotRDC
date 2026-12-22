#include "common.h"

static volatile unsigned cases, failures;
static _Alignas(16) u32 packet[16];
static const f32 position[4]={-13,4.5f,8,-6};
static const f32 rgba[4]={2,0.25f,0.5f,99};
static void snapshot(int active, int recorded) {
    for(unsigned mask=0;mask<32;++mask) {
        f32 p[4]={31,31,31,31}, c[4]={32,32,32,32}, n=33,f=34,h=35;
        failures+=func_00209270(mask&1?p:NULL,mask&2?c:NULL,mask&4?&n:NULL,
                                mask&8?&f:NULL,mask&16?&h:NULL)!=active;
        for(unsigned i=0;i<4;++i) {
            failures+=p[i]!=((mask&1)?(recorded?position[i]:0):31);
            failures+=c[i]!=((mask&2)?(recorded?rgba[i]:0):32);
        }
        failures+=n!=((mask&4)?(recorded?2:0):33) ||
                  f!=((mask&8)?(recorded?6:0):34) ||
                  h!=((mask&16)?(recorded?8:0):35);
        ++cases;
    }
}
__attribute__((noinline)) int dotr_point_result(void) { return failures!=0; }
int main(void) {
    snapshot(0,0);
    for(unsigned pass=0;pass<4;++pass) {
        f32 p[4],c[4]; __builtin_memcpy(p,position,16); __builtin_memcpy(c,rgba,16);
        __builtin_memset(packet,0xab,sizeof(packet));
        s32 end=func_00209110((s32)(packet+2),pass&1?NULL:p,pass&2?NULL:c,2,6,8);
        failures+=end!=(s32)(packet+14);
        failures+=packet[0]!=0xabababab || packet[1]!=0xabababab ||
                  packet[14]!=0xabababab || packet[15]!=0xabababab;
        failures+=packet[2]!=0x10000002 || packet[3]!=0 ||
                  packet[4]!=0x11000000 || packet[5]!=0x6c020054;
        const f32 values[]={4.5f,8,-6,12,2,0.25f,0.5f,2};
        for(unsigned i=0;i<8;++i) {
            f32 value; __builtin_memcpy(&value,packet+6+i,4);
            failures+=value!=(pass?0:values[i]);
        }
        ++cases;
        __builtin_memset(p,0,sizeof(p)); __builtin_memset(c,0,sizeof(c));
        snapshot(pass==0,1);
    }
    return dotr_point_result();
}
