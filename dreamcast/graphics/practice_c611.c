#include "practice_c611.h"
#include "dreamcast/c611_draw.h"
#include "dreamcast/geom_transform.h"
#include <errno.h>
#include <math.h>
#include <string.h>

static dotr_practice_c611_t *active;
typedef struct { float x,y,z,w,uw,vw; } corner_t;

int dotr_practice_c611_begin(dotr_practice_c611_t *s, dotr_field_packet_buffer_t *span,
                             const pvr_poly_hdr_t *slash, const pvr_poly_hdr_t *wave,
                             const pvr_poly_hdr_t *flash, float x, float y) {
    if(active) return -EBUSY;
    if(!s || !span || !span->packets || !slash || !wave || !flash ||
       (((uintptr_t)span->packets | span->bytes) & 31) || span->bytes > span->capacity ||
       !isfinite(x) || !isfinite(y)) return -EINVAL;
    *s=(dotr_practice_c611_t){.span=span,.start=span->bytes,.next=span->bytes,
                              .slash=slash,.wave=wave,.flash=flash,.x=x,.y=y};
    active=s;
    return 0;
}

/* Only commit the public span at successful scope exit. */
static void strip(dotr_practice_c611_t *s,const pvr_poly_hdr_t *mat,const pvr_vertex_t *v,unsigned count) {
    size_t header=(mat!=s->previous)?sizeof(*mat):0, bytes=count*sizeof(*v);
    if(s->error) return;
    if(header+bytes>s->span->capacity-s->next) { s->error=-ENOSPC; return; }
    uint8_t *p=(uint8_t *)s->span->packets+s->next;
    if(header) memcpy(p,mat,header);
    memcpy(p+header,v,bytes);
    ((pvr_vertex_t *)(void *)(p+header))[count-1].flags=PVR_CMD_VERTEX_EOL;
    s->previous=mat;
    s->next+=header+bytes;
}

static pvr_vertex_t vertex(float x,float y,float u,float v,uint32_t color) {
    return (pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=x,.y=y,.z=0xffffff*0x1p-24f,
                          .u=u,.v=v,.argb=color};
}

static float distance_to(const corner_t *c,unsigned plane) {
    switch(plane) {
        case 0: return c->z-c->w;
        case 1: return 16777215.0f*c->w-c->z;
        case 2: return c->x;
        case 3: return 4095.0f*c->w-c->x;
        case 4: return c->y;
        default:return 4095.0f*c->w-c->y;
    }
}
static corner_t crossing(corner_t a,corner_t b,float t) {
#define MIX(k) (a.k+t*(b.k-a.k))
    return (corner_t){MIX(x),MIX(y),MIX(z),MIX(w),MIX(uw),MIX(vw)};
#undef MIX
}

static bool screen(dotr_practice_c611_t *s,const corner_t *c,uint32_t color,pvr_vertex_t *out) {
    if(!(c->w>0)) return false; /* A clipped homogeneous apex has no screen location. */
    const float q=1.0f/c->w, x=c->x*q,y=c->y*q;
    if(!isfinite(q) || !(x>=-1 && x<=4096 && y>=-1 && y<=4096)) {
        s->error=-ERANGE;
        return false;
    }
    *out=vertex((int)(16*x)*0x1p-4f-s->x,(int)(16*y)*0x1p-4f-s->y,c->uw*q,c->vw*q,color);
    return true;
}

/* Clip a crossing triangle rather than reusing the previous sprite's XY.
 * At constant PVR depth, UV is affine in screen space: interpolate U*W
 * and V*W at a homogeneous intersection, then divide by its new W. */
static void clipped(dotr_practice_c611_t *s,const pvr_poly_hdr_t *mat,const corner_t in[3],uint32_t color) {
    corner_t a[10],b[10],*src=a,*dst=b;
    memcpy(a,in,3*sizeof(*in));
    unsigned n=3;
    for(unsigned k=0;k<6 && n>=3;++k) {
        unsigned count=0;
        corner_t last=src[n-1]; float ld=distance_to(&last,k);
        for(unsigned i=0;i<n;++i) {
            corner_t p=src[i]; float d=distance_to(&p,k);
            if((d<0 && ld>0) || (d>0 && ld<0)) dst[count++]=crossing(last,p,ld/(ld-d));
            if(d>=0) dst[count++]=p;
            last=p; ld=d;
        }
        n=count; corner_t *swap=src; src=dst; dst=swap;
    }
    if(n<3) return;
    pvr_vertex_t v[10];
    for(unsigned i=0;i<n;++i) {
        if(!screen(s,src+i,color,v+i)) return;
    }
    for(unsigned i=2;i<n && !s->error;++i) {
        const pvr_vertex_t tri[]={v[0],v[i-1],v[i]};
        strip(s,mat,tri,3);
    }
}

static void quad(dotr_practice_c611_t *s,float points[4][4],const void *view,
                 bool wave,unsigned alpha) {
    /* The generated wave is positional; the caller owns the slash W. */
    if(wave) dotr_geom_transform_points(points,view,points,4);
    else dotr_geom_transform_batch(points,view,points,4);
    const uint32_t color=0xffffffu|(((alpha*255u+64)>>7)<<24);
    const pvr_poly_hdr_t *mat=wave?s->wave:s->slash;
    corner_t c[4]; unsigned any=0,all=63;
    float u[4],v[4];
    for(unsigned j=0;j<4;++j) {
        const float *p=points[j];
        if(!isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2]) || !isfinite(p[3])) {
            s->error=-ERANGE; return;
        }
        u[j]=wave ? (j&2?31.5f:0.5f)/32 : (j&1?33.5f:0.5f)/64;
        v[j]=wave ? (j&1?31.5f:0.5f)/32 : (j&2?63.5f:0.5f)/64;
        c[j]=(corner_t){p[0],p[1],p[2],p[3],u[j]*p[3],v[j]*p[3]};
        unsigned outside=0;
        for(unsigned k=0;k<6;++k) if(distance_to(c+j,k)<0) outside|=1u<<k;
        any|=outside; all&=outside;
    }
    if(all) return;
    if(!any) {
        pvr_vertex_t out[4];
        unsigned offscreen=15;
        for(unsigned i=0;i<4;++i) {
            if(!screen(s,c+i,color,out+i)) return;
            out[i].u=u[i]; out[i].v=v[i];
            offscreen &= (out[i].x<0) | ((out[i].x>640)<<1) |
                         ((out[i].y<16)<<2) | ((out[i].y>464)<<3);
        }
        if(!offscreen) strip(s,mat,out,4);
    } else {
        const corner_t tris[2][3]={{c[0],c[1],c[2]},{c[2],c[1],c[3]}};
        clipped(s,mat,tris[0],color); clipped(s,mat,tris[1],color);
    }
}

void dotr_practice_c611_frame(const dotr_c611_draw_t *d) {
    dotr_practice_c611_t *s=active;
    if(!s || s->error) return;
    if(!d || s->invoked || !d->slash_view || !d->wave_view || !d->table ||
       d->wave_gain>128 || d->slash_gain>128) { s->error=-EINVAL; return; }
    s->invoked=true;
    /* All three source primitives prepend to key zero. */
    if(d->slash_gain) {
        float p[4][4];
        memcpy(p,d->slash,sizeof(p));
        quad(s,p,d->slash_view,false,d->slash_gain);
    }
    if(d->wave_gain && d->frame) {
        for(unsigned i=256;i && !s->error;) {
            --i;
            const uint8_t k=d->phase+i;
            int sample=d->table[i];
            const float a=d->amplitude*(0.1f*(sample<0?-sample:sample));
            const float x=(int)d->frame*(a*d->table[k]), y=(int)d->frame*(a*d->table[(uint8_t)(k+1)]);
            const float l=x-d->size,r=x+d->size,t=y+d->size,b=y-d->size;
            float p[4][4]={{l,t,0,1},{r,t,0,1},{l,b,0,1},{r,b,0,1}};
            quad(s,p,d->wave_view,true,d->wave_gain);
        }
    }
    s->tinted=s->next!=s->start;
    s->rgb[0]=d->red; s->rgb[1]=d->green; s->rgb[2]=d->blue;
    if(d->flash && !s->error) {
        const uint32_t col=0xff000000u|0x010101u*d->flash;
        pvr_vertex_t v[4];
        for(unsigned j=0;j<4;++j) v[j]=vertex((j&1?2560:1536)-s->x,(j&2?2304:1792)-s->y,0,0,col);
        strip(s,s->flash,v,4);
    }
}

int dotr_practice_c611_end(dotr_practice_c611_t *s,dotr_duel_effect_palette_t *palette,int rc) {
    if(!s || active!=s) return -ESTALE;
    active=NULL;
    if(rc<0 || s->error) return rc<0?rc:s->error;
    if(!palette || s->span->bytes!=s->start) return -ESTALE;
    if(s->tinted) {
        palette->wave_tint=true;
        memcpy(palette->rgb,s->rgb,sizeof(s->rgb));
    }
    s->span->bytes=s->next;
    return 0;
}
