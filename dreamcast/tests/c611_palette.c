/* Link with the production duel_window_media object and a controlled palette device. */
#include "duel_window_media.h"
#include "duel_fx_ranges.h"
#include "duel_spark_ranges.h"
#include <errno.h>
#include <string.h>

static volatile unsigned checks,errors;
static unsigned writes;
static uint32_t captured[31];
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
int pvr_set_pal_entries(uint32_t first,const uint32_t *values,size_t count) {
    CHECK(first==DOTR_DUEL_FX_PALETTE_BANK*256+DOTR_DUEL_SPARK_PALETTE_FIRST && count==31);
    if(count==31) memcpy(captured,values,sizeof(captured));
    ++writes; return 0;
}
static unsigned scaled(unsigned a,unsigned b) { unsigned c=(a*b)/128; return c>255?255:c; }
__attribute__((noinline)) void c611_palette_result(void) { __asm__ volatile(""); }
int main(void) {
    static dotr_duel_window_media_t media;
    dotr_duel_effect_palette_t p={.wave_tint=true};
    media.with_glow=media.with_sparks=media.panel_palettes_active=true;
    for(unsigned i=0;i<31;++i) {
        media.effect_palette[2+i]=0xff000000u|((i*8)<<16)|((240-i*7)<<8)|(i*3);
        media.spark_palette[i]=0xff00ff00u+i;
    }
    for(unsigned t=0;t<32;++t) {
        p.rgb[0]=t*7; p.rgb[1]=255-t*3; p.rgb[2]=t*5;
        CHECK(!dotr_duel_window_media_activate_effect_palette(&media,&p));
        CHECK(!dotr_duel_window_media_activate_effect_palette(&media,&p) && writes==t+1);
        for(unsigned i=0;i<31;++i)
            CHECK(captured[i]==(0xff000000u|scaled(i*8,p.rgb[0])<<16|
                                 scaled(240-i*7,p.rgb[1])<<8|scaled(i*3,p.rgb[2])));
    }
    CHECK(writes==32);
    p.slash=true;
    CHECK(dotr_duel_window_media_activate_effect_palette(&media,&p)==-ENOTSUP && writes==32);
    p.slash=p.wave_tint=false;
    CHECK(!dotr_duel_window_media_activate_effect_palette(&media,&p) && writes==33 &&
          !memcmp(captured,media.spark_palette,sizeof(captured)));
    CHECK(!dotr_duel_window_media_activate_effect_palette(&media,&p) && writes==33);
    p=(dotr_duel_effect_palette_t){.wave_tint=true};
    CHECK(!dotr_duel_window_media_activate_effect_palette(&media,&p) && writes==34);
    for(unsigned i=0;i<31;++i) CHECK(captured[i]==0xff000000u);
    CHECK(!dotr_duel_window_media_activate_effect_palette(&media,&p) && writes==34);
    c611_palette_result(); return errors!=0;
}
