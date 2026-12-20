/* Staged C604 renderer. Callers own the prepared frame, texture residency,
 * render ticket and active TR list. Rendering never advances the effect. */
static void abbreviated_sh4_sincos(unsigned angle,float *s,float *c) {
    shz_sincos_t v=shz_sincosu16((uint16_t)angle);*s=v.sin;*c=v.cos;
}
#define ABBREVIATED_SINCOS abbreviated_sh4_sincos
#include "abbreviated_impact_geometry.h"
#undef ABBREVIATED_SINCOS
static pvr_poly_hdr_t abbreviated_impact_headers[ABBREVIATED_IMPACT_TEXTURES],fusion_spark_header;
static const unsigned abbreviated_impact_dimensions[ABBREVIATED_IMPACT_TEXTURES][2]={
    {16,256},{64,64},{32,64},{32,32},{32,32}};
static void abbreviated_impact_headers_init(const pvr_ptr_t textures[ABBREVIATED_IMPACT_TEXTURES]) {
    abbreviated_counter_headers_init(textures[ABBREVIATED_LP_TEXTURE]);
    for(unsigned i=1;i<ABBREVIATED_IMPACT_TEXTURES;++i) {
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_PAL8BPP|PVR_TXRFMT_8BPP_PAL(2)|PVR_TXRFMT_TWIDDLED,
            abbreviated_impact_dimensions[i][0],abbreviated_impact_dimensions[i][1],textures[i],PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.txr.uv_clamp=PVR_UVCLAMP_UV;c.blend.src=PVR_BLEND_SRCALPHA;c.blend.dst=PVR_BLEND_ONE;
        pvr_poly_compile(&abbreviated_impact_headers[i],&c);
    }
}
typedef struct {
    matrix_t impact,slash;
    unsigned material,vertices,headers;
    bool discard_off_camera;
} abbreviated_pvr_impact_t;
/* Camera-relative placement at source distance800. The +/-150 offset is a
 * view-space translation: depth brings sparks toward the screen centre.
 * Keep it out of the projection centre itself. */
static void abbreviated_effect_matrix(matrix_t *m,int center,float scale) {
    memset(m,0,sizeof(*m));
    (*m)[0][0]=800*scale;(*m)[1][1]=-(800*.94f*480/448)*scale;
    (*m)[2][0]=320*scale;(*m)[2][1]=240*scale;(*m)[2][3]=scale;
    (*m)[3][0]=800*center;(*m)[3][1]=800*240;(*m)[3][3]=800;
}
static void abbreviated_impact_submit(const abbreviated_fx_quad_t *q,void *user) {
    abbreviated_pvr_impact_t *state=user;
    bool fusion_spark=q->texture==ABBREVIATED_IMPACT_TEXTURES;
    assert(q->texture>0&&q->texture<=ABBREVIATED_IMPACT_TEXTURES);
    unsigned width=fusion_spark?128:abbreviated_impact_dimensions[q->texture][0];
    unsigned height=fusion_spark?64:abbreviated_impact_dimensions[q->texture][1];
    uint32_t colors[2];unsigned passes=abbreviated_modulation_colors(q->rgb,q->alpha,colors);
    if(!passes)return;
    pvr_vertex_t input[4] __attribute__((aligned(32))),output[4] __attribute__((aligned(32)));
    for(unsigned i=0;i<4;++i)input[i]=(pvr_vertex_t){
        .flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
        .x=q->vertices[i].x,.y=q->vertices[i].y,.z=q->vertices[i].z,
        .u=q->vertices[i].u/width,.v=q->vertices[i].v/height,.argb=colors[0]};
    pvr_geometry_stream_t stream={.vertices=input,.vertex_count=4,.stride=sizeof(input[0])};
    const matrix_t *m=q->kind==ABBREVIATED_SLASH?&state->slash:&state->impact;
    int projected=pvr_geometry_project(output,4,&stream,m,NULL);
    if(state->discard_off_camera&&projected<0)return;
    assert(projected==0);
    if(state->material!=q->texture) {
        const pvr_poly_hdr_t *header=fusion_spark?&fusion_spark_header:&abbreviated_impact_headers[q->texture];
        assert(pvr_prim(header,sizeof(*header))==0);
        state->material=q->texture;++state->headers;
    }
    for(unsigned pass=0;pass<passes;++pass) {
        /* Original FST sprites use affine UVs, including rotated rays.
         * Equal reciprocal depth preserves that mapping and the caller's
         * overlay order; the fork still projects positions with SH4ZAM. */
        float z=layer++;
        for(unsigned i=0;i<4;++i){output[i].argb=colors[pass];output[i].z=z;}
        assert(pvr_prim(output,sizeof(output))==0);state->vertices+=4;
    }
}
static unsigned abbreviated_draw_impact(const abbreviated_particles_t *particles,
        const abbreviated_impact_frame_t *frame,int damage) {
    if(!frame->active)return 0;
    abbreviated_pvr_impact_t p={.material=~0u};
    int center=abbreviated_impact_center(&frame->state);
    abbreviated_effect_matrix(&p.impact,center,frame->state.scale);
    abbreviated_effect_matrix(&p.slash,center,1);
    abbreviated_impact_geometry(particles,frame,abbreviated_impact_submit,&p);
    if(abbreviated_counter_visible(&frame->state))
        abbreviated_draw_counter(-damage,abbreviated_counter_center(&frame->state),frame->state.counter_alpha);
    return p.vertices*sizeof(pvr_vertex_t)+p.headers*sizeof(pvr_poly_hdr_t);
}
