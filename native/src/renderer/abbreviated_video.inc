/* C604/C605 native presentation under construction. This unit is exercised
 * by offline packet capture; the live battle path is not switched until its
 * card transit, impact, destruction and return layers are complete. Header
 * setup must use the existing TR list and disable depth writes. Both counter
 * headers bind the same PAL8 C604 atlas; only their blend factors differ. */
#include "abbreviated_counter.h"
static pvr_poly_hdr_t abbreviated_counter_header,abbreviated_counter_additive_header;
static void abbreviated_counter_headers_init(pvr_ptr_t texture) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_PAL8BPP|PVR_TXRFMT_8BPP_PAL(2)|PVR_TXRFMT_TWIDDLED,
                     16,256,texture,PVR_FILTER_NONE);
    c.gen.culling=PVR_CULLING_NONE;c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.blend.src=PVR_BLEND_SRCALPHA;c.blend.dst=PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile(&abbreviated_counter_header,&c);
    c.blend.dst=PVR_BLEND_ONE;
    pvr_poly_compile(&abbreviated_counter_additive_header,&c);
}
static void abbreviated_draw_counter(int amount,int center,unsigned alpha) {
    abbreviated_glyph_t glyphs[5];uint32_t colors[2];
    unsigned passes=abbreviated_counter_colors(alpha,colors);
    if(!passes)return;
    unsigned count=abbreviated_counter(amount,center,glyphs);
    const float sy=480.0f/448;
    for(unsigned i=0;i<count;++i) {
        const abbreviated_glyph_t *g=&glyphs[i];
        for(unsigned pass=0;pass<passes;++pass)
            quad(pass?&abbreviated_counter_additive_header:&abbreviated_counter_header,
                g->x,g->y*sy,g->w,g->h*sy,g->u/16.0f,g->v/256.0f,
                (g->u+g->uw)/16.0f,(g->v+g->vh)/256.0f,colors[pass]);
    }
}
