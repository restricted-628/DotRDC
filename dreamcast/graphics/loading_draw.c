#include "loading_draw.h"
#include <errno.h>

typedef struct { uint8_t x,y,w,h; } loading_crop_t;
typedef struct { uint16_t left; loading_crop_t crop; } loading_glyph_t;
typedef struct { uint16_t x0,y0,x1,y1; } loading_box_t;
#include "loading.generated.h"

static int submit(const void *data, size_t bytes) {
    return pvr_prim(data, bytes) < 0 ? -(errno ? errno : EIO) : 0;
}

static int flush(dotr_loading_draw_t *d) {
    unsigned used = d->used;
    d->used = 0;
    return used ? submit(d->batch, used*sizeof(d->batch[0])) : 0;
}

static void sprite_header(pvr_sprite_hdr_t *header, pvr_ptr_t vram, unsigned format,
                          unsigned width, unsigned height) {
    pvr_sprite_cxt_t c;
    pvr_sprite_cxt_txr(&c,PVR_LIST_TR_POLY,format,width,height,vram,PVR_FILTER_NONE);
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    pvr_sprite_compile(header,&c);
}

void dotr_loading_draw_init(dotr_loading_draw_t *d,pvr_ptr_t scanout,pvr_ptr_t atlas) {
    if (atlas) sprite_header(&d->atlas,atlas,PVR_TXRFMT_ARGB1555,128,64);

    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    pvr_poly_compile(&d->fade,&c);
    d->used = 0;
    if (!scanout) return;
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,
                     PVR_TXRFMT_RGB565|PVR_TXRFMT_NONTWIDDLED|PVR_TXRFMT_X32_STRIDE,
                     DOTR_LOADING_U_SIZE,DOTR_LOADING_ROWS,scanout,PVR_FILTER_NONE);
    c.txr.env=PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp=PVR_UVCLAMP_UV;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_ALWAYS;
    c.gen.culling=PVR_CULLING_NONE;
    c.gen.fog_type=PVR_FOG_DISABLE;
    pvr_poly_compile(&d->image,&c);
}

typedef struct { uint32_t a,b,c; } crop_uv_t;

static crop_uv_t crop_uv(const loading_crop_t *c) {
    float u=c->x/128.f, v=c->y/64.f;
    return (crop_uv_t){PVR_PACK_16BIT_UV(u,(c->y+c->h)/64.f),
                       PVR_PACK_16BIT_UV(u,v),PVR_PACK_16BIT_UV((c->x+c->w)/128.f,v)};
}

static int rect(dotr_loading_draw_t *d,float x0,float y0,float x1,float y1,crop_uv_t uv) {
    pvr_sprite_txr_t *s = &d->batch[d->used++];
    *s = (pvr_sprite_txr_t){
        .flags=PVR_CMD_VERTEX_EOL,
        .ax=x0,.ay=y1,.az=1,.bx=x0,.by=y0,.bz=1,.cx=x1,.cy=y0,.cz=1,.dx=x1,.dy=y1,
        .auv=uv.a,.buv=uv.b,.cuv=uv.c
    };
    return d->used == sizeof(d->batch)/sizeof(*s) ? flush(d) : 0;
}

static unsigned scale(unsigned n) { return n >= 128 ? 255 : (n*255+64)>>7; }

static int crop(dotr_loading_draw_t *d,const loading_crop_t *c,int x,int y) {
    return rect(d,x,y,x+c->w,y+c->h,crop_uv(c));
}

static int fades(dotr_loading_draw_t *d,const dotr_loading_frame_t *f,int top) {
    if (!f->fade_count) return 0;
    int rc=submit(&d->fade,sizeof(d->fade));
    for (unsigned i=0; !rc && i<f->fade_count; i++) {
        const dotr_fade_color_t *color=&f->fades[i];
        uint32_t argb=scale(color->opacity)<<24 | (uint32_t)color->red<<16 |
                      (uint32_t)color->green<<8 | color->blue;
        pvr_vertex_t v[4];
        for (unsigned j=0; j<4; j++)
            v[j]=(pvr_vertex_t){.flags=j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                .x=(j&1)?640:0,.y=top+((j&2)?448:0),.z=1,.argb=argb};
        rc=submit(v,sizeof(v));
    }
    return rc;
}

int dotr_loading_draw_base(dotr_loading_draw_t *d,const dotr_loading_frame_t *f,int top) {
    d->used=0;
    int rc=fades(d,f,top);
    const dotr_loading_layer_t *l=&f->layer;
    if (rc || !l->draw_atlas) return rc;
    unsigned count=l->draw_previous ? 560 : l->prefix_cells;
    if (l->tile_alpha && count) {
        d->atlas.argb=(scale(l->tile_alpha)<<24)|0xffffff;
        rc=submit(&d->atlas,sizeof(d->atlas));
        /* One complete row per submission. The previous page starts at
         * most once in each column; subsequent rows change Y only. */
        const crop_uv_t current=crop_uv(&pages[l->page]);
        const crop_uv_t previous=l->draw_previous ? crop_uv(&pages[l->previous_page]) : current;
        const unsigned width=sizeof(d->batch)/sizeof(d->batch[0]);
        for (unsigned first=0,row=0; !rc && first<count; first+=width,++row) {
            const unsigned n=count-first < width ? count-first : width;
            /* Signed screen coordinates keep SH-4 conversion single precision. */
            const float y=top+4+(int)row*24+(row>=8 ? 48 : 0);
            for (unsigned col=0;col<n;++col) {
                pvr_sprite_txr_t *s=&d->batch[col];
                if (!row) {
                    const float x=5+18*(int)col;
                    *s=(pvr_sprite_txr_t){.flags=PVR_CMD_VERTEX_EOL,
                        .ax=x,.az=1,.bx=x,.bz=1,.cx=x+18,.cz=1,.dx=x+18,
                        .auv=current.a,.buv=current.b,.cuv=current.c};
                }
                if (first+col-l->prefix_cells < width) {
                    s->auv=previous.a; s->buv=previous.b; s->cuv=previous.c;
                }
                s->ay=s->dy=y+24;
                s->by=s->cy=y;
            }
            rc=submit(d->batch,n*sizeof(*d->batch));
        }
    }
    if (rc || !l->label_rgba[3]) return rc;
    const uint8_t *rgba=l->label_rgba;
    d->atlas.argb=(scale(rgba[3])<<24)|(scale(rgba[2])<<16)|(scale(rgba[1])<<8)|scale(rgba[0]);
    rc=submit(&d->atlas,sizeof(d->atlas));
    for (unsigned i=0; !rc && i<sizeof(glyphs)/sizeof(*glyphs); ++i)
        rc=crop(d,&glyphs[i].crop,glyphs[i].left,top+212);
    return rc ? rc : flush(d);
}

/* ATE GREATER zero keeps the old pixel on a zero-alpha fragment. With
 * FBA disabled, PSMCT16S preserves bit 7 of the last passing alpha.
 * The original TEXA maps that bit to either zero or 128. */
static bool background_bit(const dotr_loading_frame_t *f) {
    for (unsigned i=f->fade_count; i>0; --i)
        if (f->fades[i-1].opacity) return f->fades[i-1].opacity==128;
    return false;
}

bool dotr_loading_has_feedback(const dotr_loading_frame_t *f) {
    const dotr_loading_layer_t *l=&f->layer;
    const bool tiles=l->draw_atlas && l->tile_alpha && (l->draw_previous || l->prefix_cells);
    const bool label=l->draw_atlas && l->label_rgba[3];
    if (!background_bit(f))
        return (label && l->label_rgba[3]==128) || (tiles && l->tile_alpha==128);
    if (tiles || label) return true;
    /* Blending an all-black frame with its preceding row is a no-op.
     * Only the last nontransparent fade matters: it covers the screen. */
    for (unsigned i=f->fade_count; i>0; --i) {
        const dotr_fade_color_t *c=&f->fades[i-1];
        if (c->opacity) return c->red || c->green || c->blue;
    }
    return false;
}

/* In the framebuffer copy, dy=12 is 12/16 of a pixel. The GS sample
 * centers and point filter select the preceding row. Clip after shifting.
 * 1024-wide targets exceed the sprite UV precision at a single-pixel edge
 * above x=256, so the exact framebuffer coordinates use float-UV quads. */
static int screen_span(int x0,int y0,int x1,int y1,int shift) {
    if (y1>448-shift) y1=448-shift;
    if (x0>=x1 || y0>=y1) return 0;
    pvr_vertex_t quad[4];
    for (unsigned i=0; i<4; ++i) {
        int x=(i&1)?x1:x0, y=(i&2)?y1:y0;
        quad[i]=(pvr_vertex_t){.flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=x,.y=y+16+shift,.z=1,.u=x/(float)DOTR_LOADING_U_SIZE,.v=y/(float)DOTR_LOADING_ROWS,
            .argb=shift ? 0x80ffffff : 0xffffffff};
    }
    return submit(quad,sizeof(quad));
}

static int field_half(unsigned cells,int top,bool bg,bool tile) {
    if (bg==tile) return bg ? screen_span(0,top,640,top+192,1) : 0;
    unsigned full=cells/35, partial=cells%35;
    int next=top+24*full;
    int rc=0;
    if (tile) {
        if (full) rc=screen_span(5,top,635,next,1);
        if (!rc && partial) rc=screen_span(5,next,5+18*partial,next+24,1);
    } else {
        rc=screen_span(0,top,5,next+(partial?24:0),1);
        if (!rc && full) rc=screen_span(635,top,640,next,1);
        if (!rc && partial) {rc=screen_span(5+18*partial,next,640,next+24,1);next+=24;}
        if (!rc) rc=screen_span(0,next,640,top+192,1);
    }
    return rc;
}

int dotr_loading_draw_feedback(dotr_loading_draw_t *d,const dotr_loading_frame_t *f) {
    const dotr_loading_layer_t *l=&f->layer;
    int rc=submit(&d->image,sizeof(d->image));
    if (!rc) rc=screen_span(0,0,640,448,0);
    bool bg=background_bit(f);
    unsigned cells=l->draw_atlas && l->tile_alpha ? (l->draw_previous?560:l->prefix_cells) : 0;
    bool tile=l->tile_alpha==128;
    if (!rc && bg) rc=screen_span(0,0,640,4,1);
    if (!rc) rc=field_half(cells>280?280:cells,4,bg,tile);
    if (!rc && bg) rc=screen_span(0,196,640,212,1);
    bool text=l->draw_atlas && l->label_rgba[3] ? l->label_rgba[3]==128 : bg;
    if (text==bg) {
        if (!rc && bg) rc=screen_span(0,212,640,236,1);
    } else {
        const loading_box_t *boxes=text?ink:paper;
        unsigned count=text?sizeof(ink)/sizeof(*ink):sizeof(paper)/sizeof(*paper);
        for (unsigned i=0; !rc && i<count; ++i)
            rc=screen_span(boxes[i].x0,boxes[i].y0,boxes[i].x1,boxes[i].y1,1);
    }
    if (!rc && bg) rc=screen_span(0,236,640,244,1);
    if (!rc) rc=field_half(cells>280?cells-280:0,244,bg,tile);
    if (!rc && bg) rc=screen_span(0,436,640,448,1);
    return rc;
}
