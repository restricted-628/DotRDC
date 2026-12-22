#include "common.h"

static volatile unsigned cases, failures;
static _Alignas(16) u32 buf[28], expected[28];
__attribute__((noinline)) int dotr_flush_result(void) { return failures!=0; }
int main(void) {
    static const u32 words[]={0x10000002,0,0x11000000,0x51000002,
        0x8001,0x10000000,0x0e,0, 1,0,0x3f,0};
    /* Unclosed tag words round up to the next quadword before CNT. */
    for(unsigned off=0;off<4;++off) {
        unsigned first=4+off, aligned=(first+3)&~3u;
        for(unsigned i=0;i<28;++i) expected[i]=buf[i]=0xd15c00d0+i;
        for(unsigned i=first;i<aligned;++i) expected[i]=0;
        __builtin_memcpy(expected+aligned,words,sizeof(words));
        __builtin_memset(D_0032A5E0,0x6d,32);
        failures+=func_0020F290((s32)(buf+first))!=(s32)(buf+aligned+12);
        failures+=__builtin_memcmp(expected,buf,sizeof(buf))!=0;
        u32 state[8],tag[4]; __builtin_memcpy(state,D_0032A5E0,32);
        __builtin_memcpy(tag,&D_0032A600,16);
        failures+=state[0]!=(u32)(buf+aligned+12) || state[1]!=(u32)(buf+first) ||
            state[2]!=0 || state[3]!=0 || state[4]!=0x6d6d6d6d || state[5]!=0 ||
            state[6]!=0x6d6d6d6d || state[7]!=0x6d6d6d6d;
        failures+=tag[0]!=0x8000 || tag[1]!=0x10000000 || tag[2]!=14 || tag[3]!=0;
        ++cases;
    }
    static _Alignas(16) u32 file[72], want[72];
    for(s32 count=-1;count<=3;++count) {
        for(unsigned i=0;i<72;++i) file[i]=i+8;
        file[0x58/4]=count; file[0x10/4]=0x60;
        __builtin_memcpy(want,file,sizeof(file)); want[3]=(u32)file;
        for(int i=0;i<count;++i) want[(0x64+0x30*i)/4]+=(u32)file;
        func_0020F250((s32)file);
        failures+=__builtin_memcmp(file,want,sizeof(file))!=0;
        ++cases;
    }
    return dotr_flush_result();
}
