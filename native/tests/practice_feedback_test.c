#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "practice_feedback.h"
int main(void) {
    unsigned samples=0;
    for(unsigned bank=0;bank<2;++bank) {
        uint32_t frame=0x180000u+bank*0x400000u;
        for(unsigned strip=0;strip<PRACTICE_FEEDBACK_STRIPS;++strip) {
            pvr_vertex_t q[4];practice_feedback_strip(q,strip,bank,192);
            assert(q[0].x==strip*2&&q[1].x==strip*2+2&&q[0].y==0&&q[2].y==480);
            assert(q[3].flags==PVR_CMD_VERTEX_EOL&&q[0].argb==0xc0ffffff);
            for(unsigned y=0;y<480;++y)for(unsigned pixel=0;pixel<2;++pixel) {
                float u=q[0].u+(q[1].u-q[0].u)*(pixel+.5f)/2;
                float v=q[0].v+(q[2].v-q[0].v)*(y+.5f)/480;
                unsigned tx=(unsigned)floorf(u*1024),ty=(unsigned)floorf(v*1024);
                assert(tx<640&&ty<960);
                uint32_t physical=((frame*2)&0x7fffff)+2*(ty*640+tx);
                uint32_t logical=frame+2*(y*640+strip*2+pixel);
                uint32_t expected=(logical&0x3ffffc)*2+(logical&3)+((logical&0x400000)?4:0);
                assert(physical==expected);++samples;
            }
        }
    }
    assert(sizeof(pvr_vertex_t)==32&&PRACTICE_FEEDBACK_BYTES==40992);
    puts("FRAMEBUFFER FEEDBACK ADDRESS MODEL PASS pixels=614400 banks=2 nearest_centers=1 geometry_bytes=40992 extra_texture_bytes=0 GPU=0");
    return 0;
}
