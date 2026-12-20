#ifndef DOTR_ABBREVIATED_COUNTER_H
#define DOTR_ABBREVIATED_COUNTER_H
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
/* C604's fixed (non-rolling) LP glyph layout in logical 640x448 space.
 * Keep source color/alpha separate from PVR conversion: RGB 128 is unity
 * for this textured path, and GS ALPHA 0x88 discards destination color.
 * No draw or allocation is performed by this packet-independent preparation. */
typedef struct {int16_t x,y,w,h,u,v,uw,vh;} abbreviated_glyph_t;
static inline unsigned abbreviated_counter(int amount,int center_x,abbreviated_glyph_t out[5]) {
    assert(amount>=-9999&&amount<=9999);
    unsigned glyphs[5],count=1;
    glyphs[0]=amount<0?10:11;
    unsigned value=amount<0?(unsigned)-amount:(unsigned)amount;
    unsigned divisor=value>=1000?1000:value>=100?100:value>=10?10:1;
    do {glyphs[count++]=value/divisor;value%=divisor;divisor/=10;} while(divisor);
    for(unsigned i=0;i<count;++i)out[i]=(abbreviated_glyph_t){
        .x=center_x-(int)count*15+(int)i*30,.y=200,.w=30,.h=48,
        .u=0,.v=8+16*glyphs[i],.uw=10,.vh=16};
    return count;
}

/* The admitted atlas has binary alpha. Bake the source fade into RGB, keeping
 * texture alpha as the coverage mask: GS 0x88 replaces covered pixels while
 * ExSortPrim's TEST 0x5000d rejects zero-alpha pixels. Splitting gains above
 * unity avoids clamping the red channel before the fade. First pass uses
 * SRCALPHA/INVSRCALPHA, optional excess uses SRCALPHA/ONE, both in TR.
 * Packed PVR modulation is quantized; the host check bounds that difference
 * separately from the byte-exact glyph layout. */
static inline unsigned abbreviated_modulation_colors(uint32_t rgb,unsigned alpha,uint32_t colors[2]) {
    assert(alpha<=128);
    if(!alpha)return 0;
    colors[0]=colors[1]=UINT32_C(0xff000000);
    bool extra=false;
    for(unsigned k=0;k<3;++k) {
        unsigned gain=(((rgb>>(8*k))&255)*alpha*255u+8192u)/16384u;
        colors[0]|=(gain>255?255:gain)<<(8*k);
        if(gain>255) {colors[1]|=(gain-255)<<(8*k);extra=true;}
    }
    return extra?2:1;
}
static inline unsigned abbreviated_counter_colors(unsigned alpha,uint32_t colors[2]) {
    return abbreviated_modulation_colors(0xb05060,alpha,colors);
}
#endif
