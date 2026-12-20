#pragma once
#include <stdbool.h>
#include <stdint.h>

/* lSzGame_DrawTitle_Pipe: coordinates are in the original 640x448 viewport.
 * D_0028FF28 = {0,12,20,32,0,12,16,28}; stretch the centre, not the corners. */
typedef struct { float x,y,w,h,u,v,uw,vh; uint32_t color; } title_quad_t;
typedef void (*title_emit_t)(void *,title_quad_t);
static inline void title_menu_quads(unsigned selected,unsigned alpha,title_emit_t emit,void *user) {
    uint32_t a=(alpha*255u/128u)<<24;
    for(unsigned i=0;i<4;++i)
        emit(user,(title_quad_t){192,32+i*112,256,48,.5f,i*48+.5f,256,48,
             a|(i==selected?0xffffffu:0x808080u)});
    const float uvx[]={0,12,20},uvy[]={0,12,16};
    const float srcw[]={12,8,12},srch[]={12,4,12};
    const float dstw[]={12,248,12},dsth[]={12,40,12};
    float y=24+selected*112;
    for(unsigned row=0;row<3;++row) {
        float x=184;
        for(unsigned col=0;col<3;++col) {
            emit(user,(title_quad_t){x,y,dstw[col],dsth[row],uvx[col]+.5f,
                 208+uvy[row]+.5f,srcw[col],srch[row],a|0xffffff});
            x+=dstw[col];
        }
        y+=dsth[row];
    }
    emit(user,(title_quad_t){146,24+selected*112,38,64,218.5f,192.5f,38,64,a|0xffffff});
    emit(user,(title_quad_t){494,24+selected*112,-38,64,217.5f,192.5f,38,64,a|0xffffff});
}
static inline unsigned title_prompt_alpha(unsigned intensity,unsigned menu_alpha) {
    return ((128-menu_alpha)*intensity)>>7;
}

/* SzView_Set_Pipe sets distance800 and aspectY .94. Rose_Pipe replaces
 * the view's eye and clip range, then maps its 640x448 image to 32x32. */
static inline void title_ornament_position(unsigned side,unsigned selected,
                                           float x,float y,float reciprocal,
                                           float *screen_x,float *screen_y) {
    *screen_x=(side?475:165)-.5f+x*(800.0f*32/640)*reciprocal;
    *screen_y=(56+selected*112-.5f-y*(800.0f*.94f*32/448)*reciprocal)*(480.0f/448);
}
