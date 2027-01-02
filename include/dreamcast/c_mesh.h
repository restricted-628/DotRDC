#ifndef DOTR_C_MESH_H
#define DOTR_C_MESH_H
#include "dreamcast/c_scene_draw.h"

/* A fixed member owns the transient vertex attributes. The first 16 bytes
 * describe their layout and sampler directly, not a DMA tag or register
 * list. A sheet handle is an ordinal, never an address in VRAM. */
enum dotr_mesh_layout {
    DOTR_MESH_ACTOR=254, DOTR_MESH_DISPLAY=255,
    DOTR_MESH_LIT=1, DOTR_MESH_SHEET, DOTR_MESH_COLOR, DOTR_MESH_FLAT,
    DOTR_MESH_TRI, DOTR_MESH_LINE, DOTR_MESH_HISTORY,
    DOTR_MESH_SPRITE, DOTR_MESH_RECT, DOTR_MESH_LIT_TRI, DOTR_MESH_SEGMENT, DOTR_MESH_LIMIT
};
enum dotr_mesh_blending {
    DOTR_MESH_ADD, DOTR_MESH_OVER, DOTR_MESH_COPY, DOTR_MESH_DARK, DOTR_MESH_KEEP,
    DOTR_MESH_DIFFERENCE, DOTR_MESH_INVERT, DOTR_MESH_MASK
};
typedef struct {
    unsigned char layout, blend, surface, texels;
    unsigned char filter, crop, perspective, reserved;
    short bounds[4];
} __attribute__((may_alias)) dotr_mesh_t;
_Static_assert(sizeof(dotr_mesh_t)==16,"C attribute base");

static inline unsigned dotr_mesh_operation(unsigned sel) {
    return sel==2 ? DOTR_MESH_ADD : sel==1 ? DOTR_MESH_OVER : DOTR_MESH_KEEP;
}
static inline void dotr_mesh_begin(void *p,unsigned kind) {
    *(dotr_mesh_t *)p=(dotr_mesh_t){.layout=kind};
}
static inline void dotr_mesh_texels(void *p) { ((dotr_mesh_t *)p)->texels=1; }
static inline void dotr_mesh_quad(void *p) {
    dotr_mesh_begin(p,DOTR_MESH_LIT);
    dotr_mesh_texels(p);
}
static inline void dotr_mesh_plain(void *p,unsigned dark) {
    dotr_mesh_begin(p,DOTR_MESH_COLOR);
    ((dotr_mesh_t *)p)->blend=dark ? DOTR_MESH_DARK : DOTR_MESH_ADD;
}
static inline void dotr_mesh_blend(void *p,unsigned op) {
    ((dotr_mesh_t *)p)->blend=op;
}
static inline unsigned dotr_mesh_view(unsigned category,unsigned id) {
    return category==4 ? id+1 : category==5 ? id+17 : id+23;
}
static inline void dotr_mesh_sheet(void *out,unsigned id) {
    unsigned h=dotr_mesh_view(4,id);
    __builtin_memcpy(out,&h,4);
}
static inline void dotr_mesh_surface(void *p,unsigned h,unsigned filter) {
    dotr_mesh_t *mesh=p;
    mesh->surface=h;
    mesh->filter=filter;
}
static inline void dotr_mesh_crop(void *p,const void *rect) {
    dotr_mesh_t *mesh=p;
    mesh->crop=1;
    __builtin_memcpy(mesh->bounds,rect,8);
}
static inline void dotr_mesh_color(void *dst,const void *src) {
    __builtin_memcpy(dst,src,4);
}
static inline void dotr_mesh_tint(void *dst,const void *src) {
    float one=1.f;
    dotr_mesh_color(dst,src);
    __builtin_memcpy((unsigned char *)dst+4,&one,4);
}
static inline void dotr_mesh_palette(unsigned char *out,int unused,int i) {
    static const unsigned char rgb[10][3]={{255,255,255},{255,0,0},{0,255,0},{0,0,255},
        {255,255,0},{255,0,255},{0,255,255},{255,128,255},{128,0,255},{255,128,0}};
    (void)unused;
    __builtin_memcpy(out,rgb[(unsigned)i<10 ? i : 0],3);
}
static inline int dotr_mesh_frames(const void *rect) {
    const float *v=rect;
    return (int)((v[1] ? v[1]/v[3] : 0.f)+(int)(v[0] ? v[0]/v[2] : 0.f)*(1.f/v[3]));
}
void dotr_mesh_rect(void *p,const void *rect,unsigned turn);
void dotr_mesh_particle(void *p,void *state,unsigned index);
void dotr_mesh_half(void *p,void *state,unsigned half);
void dotr_mesh_cell(void *p,void *state);
/* Local bindings occupy 1..8, the sixteen common sheets use 9..24. */
static inline unsigned dotr_b_sheet(unsigned group,unsigned slot) {
    if(group==4 && slot<16) return 9+slot;
    return group==5 && slot<8 ? 1+slot : 0;
}
static inline void dotr_b_mesh_bind(void *out,unsigned group,unsigned slot) {
    unsigned view=dotr_b_sheet(group,slot);
    __builtin_memcpy(out,&view,sizeof view);
}
static inline unsigned dotr_b_blend(const void *rect) {
    unsigned mode=((const unsigned char *)rect)[5];
    return mode==1 ? DOTR_MESH_OVER : mode==3 ? DOTR_MESH_DARK :
           mode==4 ? DOTR_MESH_KEEP : DOTR_MESH_ADD;
}
static inline void dotr_b_bounds(void *p,const void *rect) {
    int sides[4];
    __builtin_memcpy(sides,(const char *)rect+8,16);
    short crop[]={sides[0],sides[2],sides[1]-sides[0],sides[3]-sides[2]};
    dotr_mesh_crop(p,crop);
}
/* Run the authored post pass now, never retain a callback into a movable overlay. */
void dotr_b_mesh_post(void *(*draw)(void *));
void dotr_b_mesh_shot(void *p,int unit,unsigned filter);
unsigned dotr_b_mesh_group_begin(void);
void dotr_b_mesh_group_end(unsigned first);
void dotr_b_mesh_group_back(unsigned first);
void dotr_b_mesh_group_at(unsigned first,unsigned depth);
void dotr_b_mesh_fade(unsigned char *timer);
void dotr_b_mesh_cover(const void *attributes);
void dotr_b_previous_frame(const unsigned char bgra[4]);
void dotr_b_mesh_feedback(void *attributes,const int *x,const int *y,unsigned key);
void dotr_b_mesh_gradient(const void *top,const void *bottom,unsigned blend,unsigned key);
/* Animation samples are independent, unlike mesh vertices. A single
 * position can be just 3 floats. Groups use a 4-float input stride and
 * a byte stride between the controller's output fields. */
unsigned dotr_b_mesh_samples(const void *xyz,const void *view,void *out,float *depth,
                             unsigned count,unsigned stride);
/* Screen-space effect anchors use authored 640 x 448 pixel coordinates. */
unsigned dotr_b_mesh_anchor(const void *xyz,const void *view,void *anchor,float *depth);
int dotr_b_mesh_visible(const void *xyz,const void *view,void *out,float *depth);
/* Four independent animation samples; unlike a whole-mesh draw, failed
 * corners retain their previous screen position and W. */
static inline unsigned dotr_b_mesh_points(const float xyz[4][4],const void *view,void *first,
                                          unsigned stride,float depth[4]) {
    return dotr_b_mesh_samples(xyz,view,first,depth,4,stride)<<20;
}
static inline void dotr_mesh_sample(float dst[4],const void *point) {
    __builtin_memcpy(dst,point,3*sizeof(float));
}
void dotr_b_mesh_frame(void *rect,int index,unsigned layout);
void dotr_b_mesh_tile(void *p,const void *rect,unsigned surface);
void dotr_b_mesh_depth(const void *point,float *depth);
/* Synchronous screen edits: X,Y in view pixels, reciprocal depth, W.
 * Never store positions or depth in the attribute record. */
typedef struct { _Alignas(16) float v[4][4]; } dotr_mesh_span_t;
/* Independent corners, not an all-or-nothing mesh. One point may be
 * only three floats; four use the transform's vec4 stride. Rejected
 * corners keep their previous coordinates and W. */
unsigned dotr_mesh_span_project(float (*dst)[4],const void *xyz,const void *view,
                                float *depth,unsigned count);
static inline void dotr_mesh_span_swap(dotr_mesh_span_t *span,unsigned a,unsigned b) {
    float temp[4];
    __builtin_memcpy(temp,span->v[a],sizeof temp);
    __builtin_memcpy(span->v[a],span->v[b],sizeof temp);
    __builtin_memcpy(span->v[b],temp,sizeof temp);
}
static inline int dotr_mesh_span_visible(const float v[4]) {
    return v[0]>=1408.f && v[0]<2688.0625f && v[1]>=1600.f && v[1]<2496.0625f;
}
static inline int dotr_mesh_span_clip(float (*dst)[4],const void *xyz,const void *view,float *depth) {
    return dotr_mesh_span_project(dst,xyz,view,depth,1) && dotr_mesh_span_visible(*dst);
}
/* Project once into view pixels. Keep W for authored size/order, 1/W for PVR. */
typedef struct { float x,y,q,w; } dotr_mesh_center_t;
int dotr_b_mesh_center(const void *xyz,const void *matrix,dotr_mesh_center_t *out);
void dotr_c_scene_outline(const void *center,const void *ring,const void *view,
                          unsigned type,float size,unsigned flags,void *p);
void dotr_b_mesh_outline(const void *center,const void *ring,const void *view,
                         unsigned type,float size,unsigned flags,void *p);
int dotr_b_mesh_endpoint(const void *xyz,const void *view,dotr_mesh_center_t *out);
void dotr_b_mesh_laser(const dotr_mesh_center_t edge[2],float w0,float w1,unsigned flags,const void *p);
void dotr_b_mesh_ribbon(const void *points,const void *view,void *p);
void dotr_b_mesh_sword(dotr_mesh_span_t *station,const dotr_mesh_span_t *previous,
                       const void *points,const void *view,const void *p);
void dotr_b_mesh_cross(const dotr_mesh_center_t edge[2],float h0,float h1,const void *p);
void dotr_b_mesh_bolt(const dotr_mesh_center_t edge[2],float scale,unsigned turn,unsigned flags,const void *p);
void dotr_b_mesh_star(const dotr_mesh_center_t *c,float length,float width,float angle,unsigned flags,const void *p);
void dotr_b_mesh_square(const dotr_mesh_center_t *c,float radius,unsigned flags,const void *p);
void dotr_b_mesh_trail(const dotr_mesh_center_t edge[2],float start,float end,const void *p);
void dotr_b_mesh_beam(const dotr_mesh_center_t edge[2],float width,float length,unsigned flags,const void *p);
void dotr_b_mesh_halo(const dotr_mesh_center_t *center,float radius,float width,
                      unsigned quarters,unsigned flags,const void *fan,const void *rim);
void dotr_b_mesh_ray(const dotr_mesh_center_t edge[2],float width,unsigned flags,const void *p);
void dotr_b_mesh_billboard(const dotr_mesh_center_t *center,float hx,float hy,
                           unsigned flags,const void *p);
/* Pass NULL for both trailing corners to reuse the previous edge. */
int dotr_b_mesh_strip(dotr_mesh_span_t *span,const void *a,const void *b,
                      const void *c,const void *d,const void *view,void *p,float *depth);
int dotr_mesh_prepare(dotr_mesh_span_t *span,const void *xyz,const void *view,
                      void *attributes,float *depth);
int dotr_b_mesh_prepare_corners(dotr_mesh_span_t *span,const void *a,const void *b,
                                const void *c,const void *d,const void *view,void *p,float *depth);
void dotr_b_mesh_submit(const dotr_mesh_span_t *span,const void *p,unsigned key);
/* Eight-sided beam. A set bit means both rings projected at that
 * column. U wraps only after the last face, independently of position. */
enum { DOTR_BEAM_SIDES = 8 };
typedef struct {
    dotr_mesh_t mesh;
    unsigned char rgba[2][4];
    int u_step, v[2]; /* whole texels, before ten-bit wrapping */
} dotr_beam_row_t;
void dotr_c_scene_beam_row(const dotr_beam_row_t *row, const float lo[][4],
                           const float hi[][4], unsigned valid);
void dotr_c_scene_submit(const dotr_mesh_span_t *span,const void *p,unsigned key);
void dotr_b_mesh_spot(const void *view,void *p,float radius,float z,int count,unsigned flags);
void dotr_c_scene_spot(const void *view,void *p,float radius,float z,int count,unsigned flags);
void dotr_b_mesh_annulus(const void *view,void *p,const void *a,const void *b,
                      const void *inner,const void *outer,unsigned flags);
void dotr_c_scene_annulus(const void *view,void *p,const void *a,const void *b,
                       const void *inner,const void *outer,unsigned flags);
void dotr_b_mesh_window(const dotr_mesh_span_t *span,void *p,int dx,int dy);
int dotr_b_mesh_facing(const dotr_mesh_span_t *span);
static inline void dotr_mesh_span_depth(dotr_mesh_span_t *span,unsigned count,unsigned depth) {
    float q=(depth&0xffffffu)*0x1p-24f;
    for(unsigned i=0;i<count;++i) span->v[i][2]=q;
}
enum dotr_mesh_order {
    DOTR_ORDER_DEPTH, DOTR_ORDER_ZERO, DOTR_ORDER_LAST,
    DOTR_ORDER_FRONT, DOTR_ORDER_FRONT_BIAS,
    DOTR_DRAW_TWICE=8
};
static inline enum dotr_mesh_order dotr_mesh_sprite_order(unsigned flags,unsigned copies) {
    unsigned mode=flags&15;
    unsigned key=mode==0 ? DOTR_ORDER_DEPTH : mode==1 ? DOTR_ORDER_FRONT : DOTR_ORDER_LAST;
    return (enum dotr_mesh_order)(key | (copies==2 ? DOTR_DRAW_TWICE : 0));
}
void dotr_b_mesh_draw(void *points,const void *matrix,void *p,float *depth,enum dotr_mesh_order order);
void dotr_c_scene_draw(void *points,const void *matrix,void *p,float *depth,enum dotr_mesh_order order);
/* Apply a cached, rotated shape at the particle's post-animation position.
 * The template has no depth or texture state shared across particles. */
static inline void dotr_mesh_face(void *p,const void *view,const float x[4],const float y[4],
                                  float cx,float cy,float z,unsigned texture,unsigned flags,
                                  const void *crop) {
    _Alignas(16) float points[4][4];
    for(unsigned i=0;i<4;i++) {
        points[i][0]=cx+x[i];
        points[i][1]=cy+y[i];
        points[i][2]=z;
    }
    unsigned filter=!(flags&(1u<<24));
    if(filter && (flags&1)) dotr_mesh_crop(p,crop);
    dotr_mesh_surface(p,texture,filter);
    enum dotr_mesh_order order=flags&(1u<<19) ? DOTR_ORDER_FRONT : DOTR_ORDER_DEPTH;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_b_mesh_draw(points,view,p,NULL,order);
#else
    dotr_c_scene_draw(points,view,p,NULL,order);
#endif
}
void dotr_mesh_paint(void *points,void *p,const void *matrix,int group);
void dotr_b_mesh_draw_corners(const void *a,const void *b,const void *c,const void *d,
                              const void *matrix,void *p,float *depth,enum dotr_mesh_order order);
static inline int dotr_b_mesh_prepare_pair(dotr_mesh_span_t *span,const void *a,const void *b,const void *matrix,void *p,float *depth) {
    _Alignas(16) float points[2][4];
    if(((dotr_mesh_t *)p)->layout!=DOTR_MESH_SPRITE) return 0;
    __builtin_memcpy(points[0],a,12);
    __builtin_memcpy(points[1],b,12);
    return dotr_mesh_prepare(span,points,matrix,p,depth);
}
static inline void dotr_b_mesh_draw_pair(const void *a,const void *b,const void *matrix,
                                         void *p,float *depth,enum dotr_mesh_order order) {
    _Alignas(16) float points[2][4];
    if(((dotr_mesh_t *)p)->layout!=DOTR_MESH_SPRITE) return;
    dotr_mesh_sample(points[0],a);
    dotr_mesh_sample(points[1],b);
    dotr_b_mesh_draw(points,matrix,p,depth,order);
}
static inline void dotr_b_mesh_wrap(void *p,unsigned repeat) {
    ((dotr_mesh_t *)p)->reserved=repeat;
}
void dotr_b_mesh_wave(void *p,const void *rect,unsigned mask,unsigned span);
/* Handles 7/8 carry baked horizontal repeat and vertical border texels.
 * Preserve each authored sector and its ordered additive repetitions. */
static inline void dotr_b_mesh_ring(void *p,void *points,const void *matrix,
                                    int top,int rows,int repeats,int magic) {
    float depth;
    dotr_mesh_span_t span;
    if(!dotr_mesh_prepare(&span,points,matrix,p,&depth)) return;
    for(unsigned i=0;i<4;++i) {
        float st[2]={i&1 ? (magic ? .5f : 4.f) : 0.f,
                     (top+(i<2 ? 0 : rows))*(magic ? 1.f/256 : 1.f/128)};
        __builtin_memcpy((unsigned char *)p+24+24*i,st,8);
    }
    for(int i=0;i<=repeats;++i) dotr_b_mesh_submit(&span,p,(unsigned)depth);
}
static inline void dotr_b_mesh_line(void *p,const void *first,const void *last) {
    dotr_mesh_begin(p,DOTR_MESH_LINE);
    dotr_mesh_tint((unsigned char *)p+16,first);
    dotr_mesh_tint((unsigned char *)p+32,last);
}
static inline void dotr_b_mesh_paint(void *points,void *p,const void *matrix,unsigned line) {
    float depth;
    dotr_mesh_span_t span;
    if(!dotr_mesh_prepare(&span,points,matrix,p,&depth)) return;
    if(line) {
        unsigned char *a=(unsigned char *)p+28;
        a[0]=a[1]=a[2]=a[16]=a[17]=a[18]=255;
    }
    dotr_b_mesh_submit(&span,p,line ? 0 : (unsigned)depth);
}
void dotr_c_scene_bind(const void *source,const void *pose);
void dotr_c_scene_pose(const void *pose, unsigned depth);
#endif
