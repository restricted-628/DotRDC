#include "practice_field_glow.h"
#include "practice_effect_order.h"
#include "dreamcast/field_glow.h"
#include "dreamcast/geom_transform.h"
#include <math.h>

enum { ADD, SUB, REPLACE };
static dotr_field_glow_t *active;
extern int func_0019A5C8(void);

void dotr_field_glow_bind(pvr_poly_hdr_t *add,pvr_poly_hdr_t *replace) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
    c.gen.culling=PVR_CULLING_NONE; c.gen.shading=PVR_SHADE_GOURAUD; c.gen.fog_type=PVR_FOG_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL; c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.blend.src=PVR_BLEND_ONE; c.blend.dst=PVR_BLEND_ONE; pvr_poly_compile(add,&c);
    c.blend.dst=PVR_BLEND_ZERO; pvr_poly_compile(replace,&c);
}
int dotr_field_glow_begin(dotr_field_glow_t *s,dotr_field_packet_buffer_t *span,float x,float y,
                          const pvr_poly_hdr_t *add,const pvr_poly_hdr_t *inv,const pvr_poly_hdr_t *replace) {
    if(active) return -EBUSY;
    if(!s || !span || !span->packets || !add || !inv || !replace ||
       (((uintptr_t)span->packets|span->bytes)&31) || span->bytes>span->capacity ||
       !isfinite(x) || !isfinite(y)) return -EINVAL;
    *s=(dotr_field_glow_t){.span=span,.start=span->bytes,.x=x,.y=y,.add=add,.invert=inv,.replace=replace};
    active=s; return 0;
}
static unsigned channel(unsigned c,unsigned a) {
    unsigned v=c*a/128; return v>255 ? 255 : v;
}
static uint32_t color(unsigned r,unsigned g,unsigned b,unsigned a) {
    return 0xff000000u | channel(r,a)<<16 | channel(g,a)<<8 | channel(b,a);
}
static void append(dotr_field_glow_t *s,const dotr_glow_vertex_t v[4],unsigned key,unsigned mode) {
    if(s->used==DOTR_GLOW_LIMIT) { s->error=-ENOSPC; return; }
    unsigned i=s->used++;
    s->keys[i]=dotr_effect_ot_key(key); s->mode[i]=mode; memcpy(s->v[i],v,sizeof(s->v[i]));
}

/* Each corner is shared by two neighbouring sides. Project the twelve
 * distinct corners at most once, before ordering the visible faces. */
void dotr_practice_field_glow_frame(int *flags,const uint8_t bgra[4],float h,
                                    const void *points,const float m[16]) {
    dotr_field_glow_t *s=active;
    if(!s || s->error) return;
    if(!flags || !bgra || !points || !m) { s->error=-EINVAL; return; }
    unsigned f=*flags, mode=(f&0x800)?REPLACE:(f&0x400)?SUB:ADD;
    const unsigned a=bgra[3];
    uint32_t lit[2];
    for(unsigned i=0;i<2;++i) {
        unsigned r=bgra[2],g=bgra[1],b=bgra[0];
        if(f&0x1000) { r=(uint8_t)(func_0019A5C8()%128); g=(uint8_t)(func_0019A5C8()%128);
                       b=(uint8_t)(func_0019A5C8()%128); }
        lit[i]=color(r,g,b,a);
    }
    *flags &= ~0xf00000u;
    if(!a && mode!=REPLACE) return;
    _Alignas(16) float p[12][4];
    memcpy(p,points,4*sizeof(*p));
    unsigned n=(a==255)?12:8;
    for(unsigned i=0;i<4;++i) {
        p[i][3]=1; memcpy(p[i+4],p[i],sizeof(*p));
        p[i+4][0]+=p[i][0]/6.0f; p[i+4][2]+=p[i][2]/6.0f;
        if(n==12) { memcpy(p[i+8],p[i],sizeof(*p)); p[i+8][1]+=h; }
    }
    dotr_geom_transform_batch(p,m,p,n);
    dotr_glow_vertex_t xy[12]; unsigned visible=0;
    for(unsigned i=0;i<n;++i) {
        float w=p[i][3], q=1.0f/w, x=p[i][0]*q, y=p[i][1]*q, z=p[i][2]*q;
        if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) continue;
        if(!(w>0) || !isfinite(q)) { s->error=-ERANGE; return; }
        xy[i]=(dotr_glow_vertex_t){(int)(x*16)*0x1p-4f-s->x,(int)(y*16)*0x1p-4f-s->y,q,0};
        visible|=1u<<i;
    }
    for(unsigned ring=4;ring<n;ring+=4) for(int k=3;k>=0;--k) {
        unsigned j=(k+3)&3, mask=(1u<<j)|(1u<<k);
        if(((mask|(mask<<ring))&visible)!=(mask|(mask<<ring))) continue;
        float depth=(p[j][3]+(p[k][3]+(p[ring+k][3]+p[ring+j][3])))*0.25f;
        dotr_glow_vertex_t v[4]={xy[ring+k],xy[ring+j],xy[k],xy[j]};
        v[0].color=v[1].color=0xff000000u; v[2].color=lit[0]; v[3].color=lit[1];
        append(s,v,depth>=DOTR_EFFECT_LAST_OT_KEY?DOTR_EFFECT_LAST_OT_KEY:(unsigned)depth,mode);
    }
}
static void rect(dotr_glow_vertex_t v[4],float l,float t,float r,float b,uint32_t c) {
    for(unsigned i=0;i<4;++i) v[i]=(dotr_glow_vertex_t){i&1?r:l,i&2?b:t,0xffffff*0x1p-24f,c};
}
void dotr_practice_field_glow_flash(uint8_t r,uint8_t g,uint8_t b,uint8_t a) {
    dotr_field_glow_t *s=active;
    if(!s || s->error || !a) return;
    dotr_glow_vertex_t v[4];
    rect(v,1536-s->x,1792-s->y,2560-s->x,2304-s->y,color(r,g,b,a));
    append(s,v,0,ADD);
}
static void emit(uint8_t **out,const pvr_poly_hdr_t *header,const dotr_glow_vertex_t v[4]) {
    if(header) { memcpy(*out,header,sizeof(*header)); *out+=sizeof(*header); }
    pvr_vertex_t *dst=(void *)*out;
    for(unsigned j=0;j<4;++j)
        dst[j]=(pvr_vertex_t){.flags=j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=v[j].x,.y=v[j].y,.z=v[j].q,.argb=v[j].color};
    *out+=4*sizeof(*dst);
}
int dotr_field_glow_finish(dotr_field_glow_t *s,int invocation) {
    if(!s || s!=active) return -ESTALE;
    active=NULL;
    if(invocation<0 || s->error) return invocation<0?invocation:s->error;
    if(s->span->bytes!=s->start) return -ESTALE;
    uint16_t order[DOTR_GLOW_LIMIT];
    dotr_effect_order(s->keys,s->used,order);
    size_t bytes=0;
    for(unsigned i=0;i<s->used;++i) {
        unsigned mode=s->mode[order[i]];
        bool first=!i || mode!=s->mode[order[i-1]];
        bytes+=DOTR_EFFECT_QUAD_BYTES+first*sizeof(pvr_poly_hdr_t);
        if(mode==SUB && first) bytes+=2*(DOTR_EFFECT_QUAD_BYTES+sizeof(pvr_poly_hdr_t));
    }
    if(bytes>s->span->capacity-s->start) return -ENOSPC;
    dotr_glow_vertex_t cover[4]; rect(cover,0,16,640,464,0xffffffffu);
    uint8_t *out=(uint8_t *)s->span->packets+s->start;
    for(unsigned i=0;i<s->used;++i) {
        unsigned k=order[i],mode=s->mode[k]; bool first=!i || mode!=s->mode[order[i-1]];
        if(first && mode==SUB) emit(&out,s->invert,cover);
        emit(&out,first?(mode==REPLACE?s->replace:s->add):NULL,s->v[k]);
        if(mode==SUB && (i+1==s->used || mode!=s->mode[order[i+1]])) emit(&out,s->invert,cover);
    }
    s->span->bytes+=bytes; return 0;
}
