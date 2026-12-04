/* Independent observation: read the hardware-selected framebuffer, not the
 * source texture or a game-side "current" flag. Check every pixel. */
#include <dc/video.h>
#include <stdio.h>
#include <stdint.h>
unsigned verify_visible(unsigned short top, unsigned short bottom, unsigned split, unsigned *base) {
    vid_framebuffer_info_t f;
    if(vid_get_framebuffer_info(VID_FRAMEBUFFER_DISPLAYED,&f)<0 || !f.displayed ||
       f.pixel_mode!=PM_RGB565 || f.width!=640 || f.height!=480 || f.stride_bytes!=1280) return 1;
    *base=f.vram_offset;
    unsigned bad=0;
    volatile const uint16_t *v=f.address;
    for(unsigned y=0;y<480;++y) {
        uint16_t want=y<16 || y>=464 ? 0 : y<16+split ? top : bottom;
        for(unsigned x=0;x<640;x++) if(v[y*640+x]!=want) {
            if(!bad) printf("pixel [%u,%u] got=%04x want=%04x\n",x,y,v[y*640+x],want);
            ++bad;
        }
    }
    return bad;
}
