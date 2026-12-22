/* Exact two ramps through replay, a failed second write, and restoration. */
#include "duel_window_media.h"
#include "duel_fx_ranges.h"
#include "duel_spark_ranges.h"
#include <errno.h>
#include <string.h>

static volatile unsigned errors,checks;
static unsigned writes,fail;
static uint32_t ramps[2][31];
#define CHECK(x) do {checks++; if(!(x)) errors++;} while(0)
int pvr_set_pal_entries(uint32_t first,const uint32_t *values,size_t count) {
    unsigned slot=first-DOTR_DUEL_FX_PALETTE_BANK*256;
    CHECK(count==31 && (slot==81 || slot==DOTR_DUEL_SPARK_PALETTE_FIRST));
    if(++writes==fail) {errno=EIO;return -1;}
    if(count==31)memcpy(ramps[slot==81],values,sizeof ramps[0]);
    return 0;
}
static unsigned gain(unsigned v,unsigned channel) {v=v*channel/128;return v>255?255:v;}
__attribute__((noinline)) void seal_palette_done(void){__asm__ volatile("");}
int main(void) {
    static dotr_duel_window_media_t m;
    dotr_duel_effect_palette_t p={0};
    m.with_glow=m.with_sparks=m.with_curse=m.with_activation=m.panel_palettes_active=true;
    for(unsigned i=0;i<31;i++){
        unsigned value=(i+1)*8;
        m.effect_palette[i+2]=0xff000000u|value*0x10101u;
        m.spark_palette[i]=i+7; m.curse_palette[i]=999-i;
    }
    for(unsigned k=0;k<3;k++) {
        p.seal=k%2+1;
        unsigned prev=writes;
        CHECK(!dotr_duel_window_media_activate_effect_palette(&m,&p) && writes==prev+2);
        CHECK(!dotr_duel_window_media_activate_effect_palette(&m,&p) && writes==prev+2);
        for(unsigned i=0;i<31;i++)for(unsigned s=0;s<2;s++){
            unsigned g=p.seal==1&&s?192:224;
            unsigned r=p.seal==1?g:128;
            unsigned b=p.seal==2?224:s?128:144;
            unsigned v=8*(i+1);
            CHECK(ramps[s][i]==(0xff000000u|gain(v,r)<<16|gain(v,g)<<8|gain(v,b)));
        }
    }
    p.seal=2;fail=writes+2;
    CHECK(dotr_duel_window_media_activate_effect_palette(&m,&p)==-EIO);
    p.seal=0;
    CHECK(!dotr_duel_window_media_activate_effect_palette(&m,&p));
    CHECK(!memcmp(ramps[0],m.spark_palette,sizeof ramps[0]) && !memcmp(ramps[1],m.curse_palette,sizeof ramps[1]));
    unsigned prev=writes;p.seal=2;p.curse=true;
    m.with_numerals=true;p.positive_numeral=true;
    CHECK(dotr_duel_window_media_activate_effect_palette(&m,&p)==-ENOTSUP && prev==writes);
    CHECK(!m.positive_numeral_active);
    p=(dotr_duel_effect_palette_t){.activation_tint=true};fail=prev+2;
    CHECK(dotr_duel_window_media_activate_effect_palette(&m,&p)==-EIO && writes==prev+2);
    CHECK(!dotr_duel_window_media_activate_effect_palette(&m,&p) && writes==prev+3);
    CHECK(!dotr_duel_window_media_activate_effect_palette(&m,&p) && writes==prev+3);
    p=(dotr_duel_effect_palette_t){.slash=true,.rgb={224,224,128}};
    CHECK(!dotr_duel_window_media_activate_effect_palette(&m,&p) && writes==prev+4);
    CHECK(!memcmp(ramps[0],m.spark_palette,sizeof ramps[0]));
    ++p.rgb[2];
    CHECK(!dotr_duel_window_media_activate_effect_palette(&m,&p) && writes==prev+5);
    CHECK(!dotr_duel_window_media_activate_effect_palette(&m,&p) && writes==prev+5);
    seal_palette_done();return 0;
}
