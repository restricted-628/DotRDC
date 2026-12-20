/* C605: source flame cells use column-major animation, flakes row-major.
 * Prepared independent cells provide true PVR bilinear edge clamping. */
#include "abbreviated_destruction.h"
#include "dotrdc_math.h"
#define ABBREVIATED_DESTRUCTION_TEXTURES 18
static pvr_poly_hdr_t abbreviated_destruction_headers[ABBREVIATED_DESTRUCTION_TEXTURES];
static void abbreviated_destruction_headers_init(const pvr_ptr_t textures[ABBREVIATED_DESTRUCTION_TEXTURES]) {
    for(unsigned i=0;i<ABBREVIATED_DESTRUCTION_TEXTURES;++i) {
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_ARGB1555|PVR_TXRFMT_TWIDDLED,
            32,32,textures[i],PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.txr.uv_clamp=PVR_UVCLAMP_UV;c.blend.src=PVR_BLEND_SRCALPHA;c.blend.dst=PVR_BLEND_ONE;
        pvr_poly_compile(&abbreviated_destruction_headers[i],&c);
    }
}
typedef struct {matrix_t matrices[2];unsigned material,bytes;} abbreviated_pvr_destruction_t;
static void abbreviated_destruction_submit(const abbreviated_destruction_quad_t *q,void *user) {
    abbreviated_pvr_destruction_t *s=user;
    assert(q->side<2&&q->kind<2&&q->frame<(q->kind?8u:10u));
    unsigned material=q->frame+(q->kind?10:0);
    uint32_t colors[2];unsigned passes=abbreviated_modulation_colors(0x808080,q->alpha,colors);
    if(!passes)return;
    assert(passes==1);
    pvr_vertex_t in[4] __attribute__((aligned(32))),out[4] __attribute__((aligned(32)));
    for(unsigned i=0;i<4;++i)in[i]=(pvr_vertex_t){.flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
        .x=q->xy[i][0],.y=q->xy[i][1],.z=0,
        .u=i&1?(q->kind?1:23.0f/32):0,.v=i&2?(q->kind?1:31.0f/32):0,.argb=colors[0]};
    pvr_geometry_stream_t stream={.vertices=in,.vertex_count=4,.stride=sizeof(in[0])};
    assert(pvr_geometry_project(out,4,&stream,&s->matrices[q->side],NULL)==0);
    if(q->kind) {
        /* Original 0x1018e0: size/(depth/256)*(screen_distance/800),
         * multiplied by20 in 12.4 screen units. Depth is800 for this
         * camera-facing plane; size6 gives a 2.4px logical half extent.
         * GS first quantizes the centre to12.4, then independently packs
         * centre+/-38.4. On the admitted positive GS coordinate range
         * this gives -39 and +38 subpixels, not a symmetric 4.8px quad. */
        float x=shz_floorf(out[0].x*16)/16,y=shz_floorf(out[0].y*(448.0f/480)*16)/16;
        for(unsigned i=0;i<4;++i) {
            out[i].x=x+(i&1?38.0f/16:-39.0f/16);
            out[i].y=(y+(i&2?38.0f/16:-39.0f/16))*(480.0f/448);
        }
    }
    if(s->material!=material) {
        assert(pvr_prim(&abbreviated_destruction_headers[material],sizeof(pvr_poly_hdr_t))==0);
        s->material=material;s->bytes+=sizeof(pvr_poly_hdr_t);
    }
    float z=layer++;for(unsigned i=0;i<4;++i)out[i].z=z;
    assert(pvr_prim(out,sizeof(out))==0);s->bytes+=sizeof(out);
}
static unsigned abbreviated_draw_destruction(const abbreviated_destruction_frame_t *frame) {
    abbreviated_pvr_destruction_t s={.material=~0u};
    abbreviated_effect_matrix(&s.matrices[0],170,1);abbreviated_effect_matrix(&s.matrices[1],470,1);
    abbreviated_destruction_geometry(frame,abbreviated_destruction_submit,&s);return s.bytes;
}
