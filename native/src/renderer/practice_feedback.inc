/* Source BTL_001 requests auto-blur levels6,4,0. Source main.c composites the
 * previous display before the final scene fade. Reuse the retired framebuffer
 * directly: no texture allocation, copy, DMA, extra scene or RTT. */
#include "practice_feedback.h"
static bool practice_feedback_history;
static pvr_ptr_t practice_feedback_sample(void) {
    const tutorial_state_t *t=tutorial_state();
    if(!practice_feedback_history||!t->blur_level||t->blackout!=128||t->entry_fade)return NULL;
    pvr_render_stage_t stage;
    /* A frame may still be in the ISP while the TA can accept more work.
     * Drop this sample if the ISP missed the deadline. */
    if(pvr_render_ticket_get_stage(&last_render,&stage)<0||stage<PVR_RENDER_STAGE_COMPLETE)return NULL;
    return pvr_get_front_buffer();
}
static void practice_feedback_draw(pvr_ptr_t front) {
    if(!front)return;
    unsigned level=tutorial_state()->blur_level;
    assert(level<=7);
    bool high_bank=((uintptr_t)front&PVR_RAM_SIZE)!=0;
    pvr_txr_set_stride(640);
    pvr_poly_cxt_t c;pvr_poly_hdr_t header;
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_RGB565|PVR_TXRFMT_NONTWIDDLED|PVR_TXRFMT_X32_STRIDE,
                     1024,1024,front,PVR_FILTER_NEAREST);
    c.gen.culling=PVR_CULLING_NONE;c.depth.comparison=PVR_DEPTHCMP_ALWAYS;c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.txr.alpha=PVR_TXRALPHA_DISABLE;c.txr.env=PVR_TXRENV_DECAL;
    c.gen.alpha=PVR_ALPHA_ENABLE;c.blend.src=PVR_BLEND_SRCALPHA;c.blend.dst=PVR_BLEND_INVSRCALPHA;
    /* DECAL retains vertex alpha without repeatedly dimming RGB by255/256. */
    pvr_poly_compile(&header,&c);assert(!pvr_prim(&header,sizeof(header)));
    enum { STRIPS_PER_BATCH=16 };
    _Static_assert(PRACTICE_FEEDBACK_STRIPS%STRIPS_PER_BATCH==0,"feedback batch size");
    pvr_vertex_t vertices[STRIPS_PER_BATCH][4] __attribute__((aligned(32)));
    for(unsigned i=0;i<PRACTICE_FEEDBACK_STRIPS;i+=STRIPS_PER_BATCH) {
        for(unsigned j=0;j<STRIPS_PER_BATCH;++j)
            practice_feedback_strip(vertices[j],i+j,high_bank,level*32);
        assert(!pvr_prim(vertices,sizeof(vertices)));
    }
}
