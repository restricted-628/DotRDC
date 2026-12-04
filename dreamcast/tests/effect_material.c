#include "common.h"

static volatile unsigned cases,failures;
#define CHECK(x) do { if(!(x)) ++failures; } while (0)
__attribute__((noinline)) int dotr_material_result(void) { return failures!=0; }
int main(void) {
    _Alignas(16) u64 packet[20],tex[10]={0}, guard=0x5aa5cafedeadbeefULL;
    const u64 blends[5]={0x8000000048ULL,0x44,0x48,0x41,0x42};
    tex[6]=0x123456789abcULL; tex[8]=0x5555555555555555ULL;
    for(int gouraud=0;gouraud<=1;++gouraud) for(int mode=!gouraud;mode<=4;++mode) {
        s32 rect[6]={0,0,3,19,8,28}; ((u8 *)rect)[5]=mode;
        __builtin_memset(packet,0,sizeof(packet)); packet[19]=guard;
        if(gouraud) { CHECK(dotr_init_textured_quad(packet)==0); }
        else { ((u16 *)packet)[0]=8; ((u16 *)packet)[1]=0x24; }
        int n=((u16 *)packet)[0], stride=gouraud?24:16;
        for(int v=0;v<4;++v) {
            u16 *uv=(u16 *)((u8 *)packet+24+v*stride); uv[0]=0x8003; uv[1]=0x4001;
        }
        if(gouraud) dotr_gouraud_texture_word(packet,rect,(s32)tex);
        else dotr_flat_texture_word(packet,rect,(s32)tex);
        for(int v=0;v<4;++v) {
            u16 *uv=(u16 *)((u8 *)packet+24+v*stride);
            CHECK(uv[0]==(0x8000|(v&1?19:3)*16) && uv[1]==(0x4000|(v&2?28:8)*16));
        }
        CHECK(packet[n+2]==blends[mode] && packet[n+3]==tex[6]);
        CHECK(packet[n+4]==((tex[8]&~0x1e0ULL)|0x60ULL));
        CHECK(packet[n+5]==(10ULL|(3ULL<<4)|(18ULL<<14)|(8ULL<<24)|(27ULL<<34)));
        CHECK(packet[19]==guard);
        ++cases;
    }
    return dotr_material_result();
}
