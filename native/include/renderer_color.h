#ifndef DOTRDC_RENDERER_COLOR_H
#define DOTRDC_RENDERER_COLOR_H
#include <stdint.h>
static inline uint32_t dotrdc_effect_color(uint32_t color,unsigned shade) {
    uint32_t result=color&0xff000000u;
    for(unsigned shift=0;shift<24;shift+=8)
        result|=((((color>>shift)&255)*shade+127)/255)<<shift;
    return result;
}
#endif
