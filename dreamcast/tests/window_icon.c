/* Exercise the two production UI entries against an actual packet stream. */
#include "common.h"
static volatile unsigned cases, failures;
DuelStateBytes duelState;
u16 D_00318118=0x6b00;
s64 alphaBlendModes[4]={0,0x0248,0,0};
u8 D_002909F4[10]={1,0,3,0,4,0,7,0,10,0};
_Alignas(16) u64 gsRegisterSets[2][7][2];
static _Alignas(16) u64 stream[112], textures[2][12];
void RhBase_GetZBufInfo(void *out) { (void)out; ++failures; }
static u64 xy(unsigned x,unsigned y) { return (u64)0x123456<<32 | y*16u<<16 | x*16u; }
static u32 uv(unsigned a,unsigned b,int fa,int fb) {
    return (a*16+(fa?-8:8))|((b*16+(fb?-8:8))<<16);
}
static void image(u64 *p,int index,int shr,int fx,int fy,int bright,u8 alpha) {
    unsigned x0=index?3:11, x1=index?7:31, y0=index?4:19, y1=index?10:39;
    unsigned w=x1-x0,h=y1-y0;
    if(shr) {w=w*3/4;h=h*3/4;}
    failures+=p[10]!=textures[index][6] || p[11]!=6 || p[13]!=0x14;
    failures+=p[14]!=(0x3f80000000000000ULL+((u32)alpha<<24)+(bright?0x808080:0x303030));
    failures+=((u32)p[16]&0x3fff3fff)!=uv(fx?x1:x0,fy?y1:y0,fx,fy) || p[17]!=3;
    failures+=((u32)p[20]&0x3fff3fff)!=uv(fx?x0:x1,fy?y0:y1,fx,fy) || p[21]!=3;
    failures+=p[18]!=xy(150,200) || p[22]!=xy(150+w,200+h);
}
__attribute__((noinline)) int dotr_window_icon_result(void) { return failures!=0; }
int main(void) {
    for(unsigned i=0;i<2;++i) {
        void *t=textures[i]; textures[i][6]=0x1100+i;
        __builtin_memcpy(duelState.b+0x6a0+4*i,&t,4);
    }
    u32 z=0x123456; __builtin_memcpy(duelState.b+0xc58,&z,4);
    for(int offset=0;offset<4;++offset) for(int shr=0;shr<2;++shr)
    for(int flips=0;flips<5;++flips) for(int mask=0;mask<16;++mask) {
        _Alignas(4) u8 bytes[14]; u8 *rec=bytes+offset;
        u8 input[10]={0,0xaf,11,0,19,0,31,0,39,0}, rgb[3]={2,4,8};
        __builtin_memcpy(rec,input,10);
        __builtin_memset(stream,0x69,sizeof(stream)); u64 *p=stream+2;
        int bg=mask&1,img=mask&2,border=mask&4,blend=mask&8?1:-1;
        int bright=offset&1, fx=flips<4 && (flips&1), fy=flips<4 && (flips&2);
        s32 end=flips==4?func_001B3C80((s32)p,rec,150,200,bg,img,border,shr,bright,rgb,blend):
            func_001B3CC0((s32)p,rec,150,200,bg,img,border,shr,fx,fy,bright,rgb,blend,0x43);
        if(bg) { failures+=p[8]!=0x3f80000080000000ULL || p[10]!=xy(150,200); p+=14; }
        if(img) { image(p,0,shr,fx,fy,bright,flips==4?0x80:0x43); p+=24; }
        if(border) { image(p,1,shr,0,0,bright,0x80); p+=24; }
        if(blend>=0) { failures+=p[8]!=0x0248 || p[10]!=0x3f8000006b020408ULL || p[12]!=xy(150,200); p+=16; }
        failures+=end!=(s32)p || *p!=0x6969696969696969ULL || stream[1]!=0x6969696969696969ULL;
        ++cases;
    }
    return dotr_window_icon_result();
}
