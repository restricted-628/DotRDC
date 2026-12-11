#include "common.h"
#include "dreamcast/scanout.h"
#include "legacy_screen.h"
#include "dreamcast/pad.h"
extern void pad_fixture_set(unsigned);
extern int printf(const char *, ...);
extern unsigned verify_visible(unsigned short,unsigned short,unsigned,unsigned *);
static unsigned n,fail;
#define CHECK(expr) do { ++n; if(!(expr)) { printf("present failure line %d\n",__LINE__); ++fail; } } while(0)
const char D_002BC2A0[]="unexpected CRT standard";
int func_00199B50(const char *s,...) { (void)s; ++fail; return -1; }
int main(void) {
    unsigned pix, off[5]={0};
    CHECK(dotr_test_init_display());
    if(!fail) {
        struct dotr_pad_sample live;
        CHECK(dotr_pad_sample(0,&live) && live.analog);
        CHECK(!dotr_pad_sample(2,&live));
        for(int i=0;i<4;i++) SzPad_Status();
        CHECK(SzPad_IsAnalog(0) && !SzPad_IsPress(0));
        SzPad_VSync(); SzPad_Act();
        /* From here only the raw Maple replies are controlled. */
        SzPad_Term(); SzPad_Init();
        SzPad_SetParam(0,2,1); SzPad_SetParam(1,2,1);
        pad_fixture_set(1);
        for(int i=0;i<4;i++) SzPad_Status();
        CHECK(SzPad_IsAnalog(0) && !SzPad_IsAnalog(1));
        SzPad_VSync(); pad_fixture_set(2); SzPad_VSync(); SzPad_Act();
        CHECK(SzPad_Check(0,0,0xffff)==0x1844 && SzPad_Check(1,0,0xffff)==0x20);
        CHECK(SzPad_GetAnalogInfo(0,0)==128 && SzPad_GetAnalogInfo(0,1)==128 &&
              SzPad_GetAnalogInfo(0,2)==0 && SzPad_GetAnalogInfo(0,3)==255);
        CHECK(!SzPad_IsPress(0) && !SzPad_GetPressInfo(0,0));
        SzPad_VSync(); SzPad_Act();
        CHECK(SzPad_Check(0,1,0xffff)==0x800 && !SzPad_Check(0,0,0xffff));
        for(int i=0;i<2;i++){SzPad_VSync();SzPad_Act();}
        CHECK(SzPad_Check(0,2,0x800)==0x800);
        pad_fixture_set(3); SzPad_Status(); SzPad_VSync(); SzPad_Act();
        CHECK(!SzPad_Check(0,1,0xffff) && !SzPad_IsAnalog(0) &&
              SzPad_GetAnalogInfo(0,2)==128 && SzPad_Check(1,1,0xffff)==0x20);
        pad_fixture_set(1);
        for(int i=0;i<4;i++) SzPad_Status();
        SzPad_VSync(); SzPad_Act();
        CHECK(SzPad_Check(0,0,0xffff)==0x1044);
        pad_fixture_set(6); SzPad_Status(); SzPad_VSync(); SzPad_Act();
        CHECK(!SzPad_IsAnalog(0) && SzPad_GetAnalogInfo(0,3)==128 &&
              !SzPad_Check(0,1,0xffff) && SzPad_Check(1,1,0xffff)==0x20);
        pad_fixture_set(5); SzPad_Status(); SzPad_VSync(); SzPad_Act();
        CHECK(!SzPad_Check(0,1,0xffff) && !SzPad_Check(1,1,0xffff));
        SzPad_Term(); pad_fixture_set(1); SzPad_Status(); SzPad_VSync(); SzPad_Act();
        CHECK(!SzPad_Check(0,1,0xffff));
        pad_fixture_set(0); SzPad_Init();
        CHECK(!SzText_GetItem(0,0) && !SzText_GetReadyItem(9,0));
        CHECK(!dotr_init_screen_layout(0,10,0x31));
        CHECK(!dotr_start_screen(0,10,0x31,0x180000,0x4000000));
        CHECK(dotr_display_get_depth(&pix)<0);
        CHECK(!dotr_display_read_page(255,63,63,&pix) && !pix);
        CHECK(dotr_display_read_page(256,0,0,&pix)<0);
        dotr_test_scanout(0);
        CHECK(!verify_visible(0,0,448,off));
        /* Controls use the SAME game command at smaller logical extents:
         * page 0..69 = red; then only the first 20 pages turn green. */
        SzGame_ClearGsMem(10,255,0,0,640,448);
        SzGame_ClearGsMem(10,0,255,0,640,128);
        CHECK(!dotr_display_read_page(0,12,3,&pix) && pix==0x3e0);
        CHECK(!dotr_display_read_page(69,12,3,&pix) && pix==31);
        CHECK(!dotr_display_read_page(70,12,3,&pix) && !pix);
        CHECK(dotr_display_present(640,448,0,10,127)<0);
        dotr_test_scanout(0);
        CHECK(!verify_visible(0x07e0,0xf800,128,off+1));
        frameBufferIndex=1; dotr_test_scanout(1);
        CHECK(!verify_visible(0,0,448,off+2));
        frameBufferIndex=2; dotr_test_scanout(0);
        CHECK(!verify_visible(0x07e0,0xf800,128,off+3));
        CHECK(off[0]!=off[1] && off[0]==off[2] && off[1]==off[3]);
        CHECK(dotr_display_present(640,448,123,10,255)<0);
        CHECK(!verify_visible(0x07e0,0xf800,128,off+4) && off[4]==off[3]);
        /* Leave the game on its initial logical parity. These two real flips
         * present first, clear the OTHER target, change packet arena and
         * leave the original RNG-driven dither commands for the next flip. */
        frameBufferIndex=0;
        int first=RhBase_GetVifPacketArea();
        CHECK(first && !((u32)first&31) && zSortList==first);
        RhBase_SetClearColorEx(0,0,255,0);
        int ticks=RhBase_FlipBuffer();
        CHECK((ticks==1 || ticks==2) && frameBufferIndex==1);
        CHECK(RhBase_GetVifPacketArea()==first+0x180000+64);
        CHECK(!verify_visible(0x07e0,0xf800,128,&pix));
        CHECK(!dotr_display_get_depth(&pix) && pix==0);
        ticks=RhBase_FlipBuffer();
        CHECK((ticks==1 || ticks==2) && frameBufferIndex==2);
        CHECK(RhBase_GetVifPacketArea()==first+64);
        CHECK(!verify_visible(0x001f,0x001f,448,&pix));
        CHECK(RhBase_Term());
    }
    printf("DOTR present %s checks=%u failures=%u offsets=%x,%x,%x,%x\n",fail?"FAIL":"PASS",n,fail,off[0],off[1],off[2],off[3]);
    return fail!=0;
}
