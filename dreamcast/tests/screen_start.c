/* Target boundary probe: inspect the game's own layout, packet and scanout
 * requests. These sinks do not issue PVR commands or claim to render pixels. */
#include "common.h"
#include "dreamcast/scanout.h"
#include "legacy_screen.h"
extern int printf(const char *, ...);
extern void thd_sleep(unsigned);
static unsigned checks, failures, clears, scanouts;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("screen FAIL line %d\n",__LINE__); } } while (0)
static int expected_base, expected_blend;
static unsigned expected_rgb;
const char D_002BC2A0[] = "unexpected video standard";
int func_00199B50(const char *fmt, ...) { (void)fmt; CHECK(0); return -1; }
void dotr_set_scanout(int w,int h,int addr,int format,int blend) {
    CHECK(w==640 && h==448 && format==10);
    CHECK(addr==expected_base && blend==expected_blend);
    ++scanouts;
}
void dotr_submit_clear_packet(const void *packet, unsigned bytes) {
    const u64 *q=packet;
    CHECK(((u32)q&15)==0 && bytes==18*16);
    if(bytes!=18*16) return;
    CHECK(q[0]==0x10000010 && q[1]==0);
    CHECK(q[2]==0x1000000000000008ULL && q[3]==14);
    CHECK(q[4]==0x0a100000 && q[5]==0x4c);
    CHECK(q[6]==0x100000100ULL && q[7]==0x4e);
    CHECK(q[8]==0x600000006000ULL && q[9]==0x18);
    CHECK(q[10]==0x03ff000003ff0000ULL && q[11]==0x40);
    CHECK(q[12]==1 && q[13]==0x1a && q[14]==1 && q[15]==0x46);
    CHECK(q[16]==1 && q[17]==0x45 && q[18]==0x30000 && q[19]==0x47);
    CHECK(q[20]==0x1000000000008006ULL && q[21]==14);
    CHECK(q[22]==0x30000 && q[23]==0x47 && q[24]==6 && q[25]==0);
    CHECK(q[26]==(0x3f80000000000000ULL|expected_rgb) && q[27]==1);
    CHECK(q[28]==0 && q[29]==5 && q[30]==0xfff0fff0ULL && q[31]==5);
    CHECK(q[32]==0x50000 && q[33]==0x47 && q[34]==0x70000000 && q[35]==0);
    ++clears;
}
int main(void) {
    static const int w[]={640,640,640,320,320,320,640,512};
    static const int h[]={448,224,224,448,224,224,512,512};
    static const int user[]={8960,4480,4480,4480,2272,2272,10240,8192};
    int x,y,addr,psm,z;
    for(int mode=0;mode<8;mode++) {
        CHECK(dotr_init_screen_layout(mode,10,0x31));
        CHECK(RhBase_GetScreenSize(&x,&y) && x==w[mode] && y==h[mode]);
        CHECK(RhBase_GetUserGsAddress()==user[mode]);
        CHECK(RhBase_GetScreenCenter(&x,&y) && x==2048 && y==2048);
        CHECK(RhBase_GetZMinMax(&x,&y) && x==0 && y==0xffffff);
    }
    CHECK(!dotr_init_screen_layout(8,10,0x31) && !dotr_init_screen_layout(0,8,0x31));
    CHECK(!dotr_init_screen_layout(0,10,0x33) && RhBase_GetScreenSize(&x,&y) && x==512);
    CHECK(dotr_init_screen_layout(0,10,0x31));
    /* Ten quadwords: count + environment data, one DIRECTHL, seven A+D
     * writes. No transport sink participates in this check. */
    _Alignas(16) u32 init[44];
    for(unsigned i=0;i<44;i++) init[i]=0xdeadbeef;
    CHECK(lRhBase_InitGsAndVif((s32)init)==(s32)(init+40));
    CHECK(init[0]==0x10000009 && init[1]==0 && init[2]==0x01000404 && init[3]==0x20000000);
    CHECK(init[4]==0x05000000 && !init[5] && !init[6] && init[7]==0x51000008);
    const u64 *tag=(const void *)(init+8);
    CHECK(tag[0]==0x1000000000008007ULL && tag[1]==14);
    CHECK(tag[2]==1 && tag[3]==0x46 && tag[4]==0x01bf0000027f0000ULL && tag[5]==0x40);
    CHECK(tag[6]==1 && tag[7]==0x1a && tag[8]==0x8000000000ULL && tag[9]==0x3b);
    CHECK(tag[10]==0xc0c0c0 && tag[11]==0x3d && tag[12]==1 && tag[13]==0x45);
    CHECK(tag[14]==0x7263051463721405ULL && tag[15]==0x44);
    CHECK(init[40]==0xdeadbeef && init[43]==0xdeadbeef);
    CHECK(RhBase_GetBufferFormatEx(1,&addr,&psm,&z) && addr==70*32 && psm==10 && z==0x31);
    CHECK(screenState[0x102]==128 && screenState[0x1f2]==128);
    RhBase_SetClearColorEx(1,2,3,4);
    CHECK(*(u32 *)(screenState+0x100)==0x04030201 && *(u32 *)(screenState+0x1f0)==0x04030201);
    expected_blend=255; dotr_test_scanout(0);
    frameBufferIndex=1; expected_base=70*32; expected_blend=127; dotr_test_scanout(1);
    SzGame_ClearGsMem(10,0,0,0,1024,1024);
    expected_rgb=0x123456; SzGame_ClearGsMem(10,0x56,0x34,0x12,1024,1024);
    for(int mode=2;mode<=3;mode++) {
        dotr_hsync_reset(mode);
        const int begin=SzGame_GetHSyncCount();
        thd_sleep(20);
        const int delta=(SzGame_GetHSyncCount()-begin)&65535;
        CHECK(delta>=250 && delta<2000);
    }
    CHECK(scanouts==2 && clears==2);
    printf("DOTR screen %s checks=%u failures=%u\n",failures?"FAIL":"PASS",checks,failures);
    return failures!=0;
}
