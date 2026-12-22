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
void dotr_b_mesh_emit(const void *p,unsigned key);
/* These two controllers request a neutral, full-window history sample
 * at key zero before drawing their other particles (last on replay). */
static inline void dotr_b_previous_frame(const unsigned char bgra[4]) {
    struct {
        dotr_mesh_t desc;
        unsigned char color[4];
        float pad, s0, t0, gap[2], s1, t1;
    } image={
        .desc={.layout=DOTR_MESH_HISTORY},
        .color={bgra[2],bgra[1],bgra[0],bgra[3]},
        .s1=640.f/1024.f,.t1=448.f/512.f
    };
    dotr_b_mesh_emit(&image,0);
}
int dotr_b_mesh_point(const void *xyz,const void *view,void *out,float *depth);
void dotr_b_mesh_frame(void *rect,int index,unsigned layout);
void dotr_b_mesh_tile(void *p,const void *rect,unsigned surface);
void dotr_b_mesh_depth(const void *point,float *depth);
int dotr_mesh_project(void *points,const void *matrix,void *p,float *depth);
void dotr_mesh_paint(void *points,void *p,const void *matrix,int group);
int dotr_b_mesh_corners(const void *a,const void *b,const void *c,const void *d,const void *matrix,void *p,float *depth);
static inline int dotr_b_mesh_pair(const void *a,const void *b,const void *matrix,void *p,float *depth) {
    _Alignas(16) float points[2][4];
    if(((dotr_mesh_t *)p)->layout!=DOTR_MESH_SPRITE) return 0;
    __builtin_memcpy(points[0],a,12);
    __builtin_memcpy(points[1],b,12);
    return dotr_mesh_project(points,matrix,p,depth);
}
static inline void dotr_b_mesh_wrap(void *p,unsigned repeat) {
    ((dotr_mesh_t *)p)->reserved=repeat;
}
void dotr_b_mesh_wave(void *p,const void *rect,unsigned mask,unsigned span,const float *depth);
/* Handles 7/8 carry baked horizontal repeat and vertical border texels.
 * Preserve each authored sector and its ordered additive repetitions. */
static inline void dotr_b_mesh_ring(void *p,void *points,const void *matrix,
                                    int top,int rows,int repeats,int magic) {
    float depth;
    if(!dotr_mesh_project(points,matrix,p,&depth)) return;
    for(unsigned i=0;i<4;++i) {
        float st[2]={i&1 ? (magic ? .5f : 4.f) : 0.f,
                     (top+(i<2 ? 0 : rows))*(magic ? 1.f/256 : 1.f/128)};
        __builtin_memcpy((unsigned char *)p+24+24*i,st,8);
    }
    for(int i=0;i<=repeats;++i) dotr_b_mesh_emit(p,(unsigned)depth);
}
static inline void dotr_b_mesh_line(void *p,const void *first,const void *last) {
    dotr_mesh_begin(p,DOTR_MESH_LINE);
    dotr_mesh_tint((unsigned char *)p+16,first);
    dotr_mesh_tint((unsigned char *)p+32,last);
}
static inline void dotr_b_mesh_paint(void *points,void *p,const void *matrix,unsigned line) {
    float depth;
    if(!dotr_mesh_project(points,matrix,p,&depth)) return;
    if(line) {
        unsigned char *a=(unsigned char *)p+28;
        a[0]=a[1]=a[2]=a[16]=a[17]=a[18]=255;
    }
    dotr_b_mesh_emit(p,line ? 0 : (unsigned)depth);
}
void dotr_c_scene_emit(const void *p,unsigned key);
void dotr_c_scene_bind(const void *source,const void *pose);
void dotr_c_scene_pose(const void *pose, unsigned depth);
#endif
