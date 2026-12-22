/* Compare the complete campaign polygon owner, including bytes not written
   by its initializer. Only the writable inputs and preexisting bytes vary. */
#include "common.h"
#include "poly_oracle.h"

enum { fan_base=0xec, meta_base=0x4ec, owner_size=meta_base+16*0x34 };
extern u8 campaignCoord[owner_size], D_0029A000[], D_0029A44C[];
extern u32 first_place[3] __asm__("_campaignPlaces");
static u8 expected[owner_size];
static unsigned checks, failures, first_offset, first_pass;
static void check(int ok, unsigned at, unsigned pass) {
    ++checks; if (!ok && !failures++) { first_offset=at; first_pass=pass; }
}
static void word(unsigned off, u32 value) {
    for (unsigned i=0;i<4;++i) expected[off+i]=(u8)(value>>(8*i));
}
__attribute__((noinline)) int campaign_poly_result(void) { return failures!=0; }
int main(void) {
    const u8 colours[16]={128,0,0,128, 0,128,0,0, 0,0,128,0, 128,128,128,128};
    const u32 moved[3]={0x3f000000,0xc1280000,0x44000000};
    check(D_0029A000==campaignCoord+0xa0,0xa0,0);
    check(D_0029A44C==campaignCoord+meta_base,meta_base,0);
    for (unsigned k=0;k<3;++k) check(first_place[k]==retail_place[k],k*4,0);
    for (unsigned pass=0;pass<2;++pass) {
        const u32 *pos=pass ? moved : retail_place;
        for(unsigned i=0;i<owner_size;++i)
            expected[i]=campaignCoord[i]=(u8)((i*37u+53u)^(pass ? 0xffu : 0));
        if(pass) for(unsigned k=0;k<3;++k) first_place[k]=moved[k];
        for(unsigned k=0;k<12;++k) word(k*4,k<4 ? 0x3f800000 : 0);
        word(0xa0,0);
        for(unsigned f=0;f<16;++f) {
            /* Two angular steps per fan; the third vertex is its centre. */
            for(unsigned v=0;v<4;++v) {
                unsigned a=(2*f+(v==3 ? 2 : v))%32;
                unsigned off=fan_base+f*64+v*16;
                word(off, v==2 ? 0 : ring[a][0]); word(off+4,0x410a6666);
                word(off+8, v==2 ? 0 : ring[a][1]); word(off+12,0);
            }
            unsigned off=meta_base+f*0x34;
            for(unsigned k=0;k<3;++k) word(off+k*4,pos[k]);
            /* +0x0c..0x1f stays untouched, not a fourth vector component. */
            word(off+0x20,0);
            for(unsigned k=0;k<16;++k) expected[off+0x24+k]=colours[k];
        }
        Taku_Camp_3D_Poly_Init();
        for(unsigned i=0;i<owner_size;++i) check(campaignCoord[i]==expected[i],i,pass);
    }
    for(unsigned k=0;k<3;++k) first_place[k]=retail_place[k];
    return campaign_poly_result();
}
