#ifndef DOTR_PRACTICE_FEEDBACK_H
#define DOTR_PRACTICE_FEEDBACK_H
#include <stdbool.h>
#include <dc/pvr.h>
/* RGB565 framebuffer words occupy alternating 32-bit halves of the texture
 * aperture. Two-pixel strips select only the matching bank. Folding each
 * 640-pixel source row into two 640-texel texture rows stays within stride
 * limits. Nearest sampling is essential: bilinear would touch the other bank.
 * See the SDK fb_tex sample for the framebuffer bank/address contract. */
enum {PRACTICE_FEEDBACK_STRIPS=320,PRACTICE_FEEDBACK_BYTES=32+320*4*32};
static inline void practice_feedback_strip(pvr_vertex_t out[4],unsigned strip,
                                           bool high_bank,unsigned alpha) {
    float x=(float)(strip*2),u=(float)((strip%160)*4+(high_bank?2:0))/1024;
    float v=(strip<160?-.5f:.5f)/1024;
    uint32_t color=(alpha<<24)|0xffffff;
    out[0]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=x,.y=0,.z=1,.u=u,.v=v,.argb=color};
    out[1]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=x+2,.y=0,.z=1,.u=u+2.f/1024,.v=v,.argb=color};
    out[2]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=x,.y=480,.z=1,.u=u,.v=v+960.f/1024,.argb=color};
    out[3]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX_EOL,.x=x+2,.y=480,.z=1,.u=u+2.f/1024,.v=v+960.f/1024,.argb=color};
}
#endif
