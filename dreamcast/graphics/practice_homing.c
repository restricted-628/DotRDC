#include "practice_homing.h"
#include "effect_packet_move.h"
#include "practice_effect_order.h"
#include "dreamcast/homing_draw.h"
#include "duel_hit_range.h"
#include <float.h>
#include <math.h>

/* Header IDs double as material-run keys. Adjacent cells that use a single
 * atlas header need only different UVs (e.g. all eight flame cells). */
enum { HIT, B0, R1=B0+8, R13=R1+10, ADD=R13+10, SUB, NUM, LINE };
static dotr_homing_capture_t *active;

static void header(pvr_poly_hdr_t *out,pvr_ptr_t addr,unsigned side,bool mask) {
    pvr_poly_cxt_t c;
    if(addr) {
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_ARGB1555|PVR_TXRFMT_TWIDDLED,
                         side,side,addr,mask ? PVR_FILTER_NONE : PVR_FILTER_BILINEAR);
        c.txr.env=PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp=PVR_UVCLAMP_UV;
    } else pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
    c.gen.culling=PVR_CULLING_NONE;
    c.gen.shading=PVR_SHADE_GOURAUD;
    c.gen.fog_type=PVR_FOG_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.blend.src=mask ? PVR_BLEND_ZERO : PVR_BLEND_SRCALPHA;
    c.blend.dst=mask ? PVR_BLEND_INVSRCALPHA : PVR_BLEND_ONE;
    pvr_poly_compile(out,&c);
}
int dotr_homing_bind(dotr_homing_materials_t *out,const pvr_txr_surface_t *s,
                     const pvr_poly_hdr_t *numeral,const dotr_practice_c557_materials_t *common) {
    if(!out || !s || !numeral || !common) return -EINVAL;
    if(!s->vram || ((uintptr_t)s->vram&31) || s->width!=128 || s->height!=128 ||
       s->format!=PVR_TXR_SURFACE_ARGB1555 || s->layout!=PVR_TXR_SURFACE_TWIDDLED ||
       s->mipmapped || s->byte_size!=32768 || s->capacity<s->byte_size) return -EBADMSG;
    uint8_t *base=s->vram;
    header(&out->hit,base,64,false);
    header(&out->hit_mask,base,64,true);
    for(unsigned i=0;i<12;i++)
        header(i<2? &out->extra_burst[i] : &out->radial[i-2],base+8192+i*2048,32,false);
    header(&out->trail,NULL,0,false);
    out->common=common; out->numeral=numeral;
    return 0;
}
int dotr_homing_begin(dotr_homing_capture_t *s,dotr_field_packet_buffer_t *span,
                      const dotr_homing_materials_t *m,float x,float y) {
    if(!s || !m || !m->common || !m->numeral || !span || !span->packets ||
       (((uintptr_t)span->packets|span->bytes)&31) || span->bytes>span->capacity ||
       !isfinite(x) || !isfinite(y)) return -EINVAL;
    if(active) return -EBUSY;
    s->span=span; s->materials=m; s->start=span->bytes; s->x=x; s->y=y;
    s->count=s->groups=s->numeral_tint=0; s->error=0; s->open=false; active=s;
    return 0;
}
void dotr_practice_homing_trail_group(int begin) {
    dotr_homing_capture_t *s=active;
    if(!s || s->error) return;
    if(s->open==!!begin || s->groups>=3) { s->error=-EBADMSG; return; }
    if(begin) s->begins[s->groups]=s->count;
    else s->ends[s->groups++]=s->count;
    s->open=!!begin;
}

typedef struct { unsigned id; float u0,v0,u1,v1; } view_t;
static bool view(view_t *v,unsigned mat,const dotr_homing_quad_t *q) {
    const int x=q->u0,y=q->v0,dx=q->u1-x,dy=q->v1-y;
    if(x<0 || y<0) return false;
    int n;
    switch(mat) {
    case DOTR_HOMING_TRAIL: *v=(view_t){.id=LINE}; return true;
    case DOTR_HOMING_NUMBER15:
        if(x || y>192 || dx!=10 || dy!=16) return false;
        *v=(view_t){NUM,0,y/256.f,10/16.f,(y+16)/256.f}; return true;
    case DOTR_HOMING_HIT7:
        if(x || y || dx!=64 || dy!=64) return false;
        *v=(view_t){HIT,0,0,1,1}; return true;
    case DOTR_HOMING_BURST0:
        if(x%32 || y%32 || x>96 || y>32 || dx!=31 || dy!=31) return false;
        *v=(view_t){B0+x/32+4*(y/32),0,0,31/32.f,31/32.f}; return true;
    case DOTR_HOMING_RADIAL1:
        if(x%24 || y%32 || x>96 || y>32 || dx!=23 || dy!=31) return false;
        *v=(view_t){R1+x/24+5*(y/32),0,0,23/32.f,31/32.f}; return true;
    case DOTR_HOMING_RADIAL13:
        if(x%20 || x>40 || y<64 || y>160 || y%32 || dx!=19 || dy!=31) return false;
        n=x/20*4+(y-64)/32;
        if(n>=10) return false;
        *v=(view_t){R13+n,0,0,19/32.f,31/32.f}; return true;
    case DOTR_HOMING_FLAME15_ADD: case DOTR_HOMING_FLAME15_SUB:
        if(x!=240 || y%16 || y>112 || dx!=15 || dy!=15) return false;
        n=y/16; {
            int u=n==7?1:103,t=n==7?103:1+18*n;
            *v=(view_t){mat==DOTR_HOMING_FLAME15_SUB?SUB:ADD,u/128.f,t/128.f,(u+15)/128.f,(t+15)/128.f};
        } return true;
    }
    return false;
}
static unsigned gain(unsigned v) { return (v*255+64)>>7; }
void dotr_practice_homing_quad(unsigned mat,unsigned key,const dotr_homing_quad_t *q) {
    dotr_homing_capture_t *s=active;
    if(!s || s->error) return;
    view_t uv;
    if(!q || !view(&uv,mat,q) || s->open!=(uv.id==LINE) || (s->open && key)) {
        s->error=-EBADMSG; return;
    }
    unsigned rgb;
    if(uv.id==NUM) {
        unsigned tint=q->r==0x60 && q->g==0xb0 && q->b==0x70 ? 2 :
                      q->r==0xb0 && q->g==0x50 && q->b==0x60 ? 1 : 0;
        if(!tint || (s->numeral_tint && tint!=s->numeral_tint)) { s->error=-EBADMSG;return; }
        s->numeral_tint=tint; rgb=0xffffff;
    } else if(uv.id==LINE) rgb=q->r<<16 | q->g<<8 | q->b;
    else {
        if(q->r!=128 || q->g!=128 || q->b!=128) { s->error=-EBADMSG;return; }
        rgb=0xffffff;
    }
    if(uv.id==HIT && (q->alpha[0]!=128 || q->alpha[1]!=128 || q->alpha[2]!=128 || q->alpha[3]!=128)) {
        s->error=-EBADMSG; return;
    }
    if(!(q->alpha[0]|q->alpha[1]|q->alpha[2]|q->alpha[3])) return;
    if(s->count==DOTR_HOMING_QUADS ||
       (s->count+1)*DOTR_EFFECT_QUAD_BYTES>s->span->capacity-s->start) { s->error=-ENOSPC;return; }
    pvr_vertex_t *dst=(void *)((uint8_t*)s->span->packets+s->start+s->count*DOTR_EFFECT_QUAD_BYTES);
    for(unsigned i=0;i<4;i++) {
        if(q->alpha[i]>128 || !(q->point[i].w>=FLT_MIN) || !isfinite(q->point[i].w)) {
            s->error=-EBADMSG; return;
        }
        dst[i]=(pvr_vertex_t){.flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=q->point[i].x*0x1p-4f-s->x,.y=q->point[i].y*0x1p-4f-s->y,
            .z=uv.id==NUM ? 0xffffff*0x1p-24f : 1.f/q->point[i].w,
            .u=i&1?uv.u1:uv.u0,.v=i&2?uv.v1:uv.v0,.argb=(gain(q->alpha[i])<<24)|rgb};
    }
    s->keys[s->count]=dotr_effect_ot_key(key); s->kinds[s->count++]=uv.id;
}
static const pvr_poly_hdr_t *material(const dotr_homing_materials_t *m,unsigned id) {
    if(id==HIT) return &m->hit;
    if(id<B0+6) return &m->common->motes[10+id-B0];
    if(id<R1) return &m->extra_burst[id-B0-6];
    if(id<R13) return &m->common->motes[id-R1];
    if(id<ADD) return &m->radial[id-R13];
    if(id==NUM) return m->numeral;
    if(id==LINE) return &m->trail;
    return &m->common->flame;
}
/* 0x88 replaces the destination with Cs*As wherever filtered As > 0.
 * A single source-over strip would leave the old color on filtered edges.
 * For a 1-bit texel expanded to 0/128, the surviving 4-bit filter phases
 * form a 31x31 square minus its four single-weight corner phases. Its
 * horizontal/vertical rectangles are the union of eight nearest taps.
 * Erase just that union, then add the bilinear color, all at the original
 * order key and depth. Both headers address the very same 8 KiB image. */
enum { HIT_TAPS=8 };
static void hit_coverage(uint8_t *dst,const pvr_poly_hdr_t *mask,const pvr_vertex_t quad[4]) {
    static const int8_t shift[HIT_TAPS][2]={
        {7,6},{7,-7},{-8,6},{-8,-7},{6,7},{6,-8},{-7,7},{-7,-8}
    };
    memcpy(dst,mask,sizeof(*mask)); dst+=sizeof(*mask);
    for(unsigned j=0;j<HIT_TAPS;j++) {
        pvr_vertex_t *tap=(void *)dst;
        for(unsigned k=0;k<4;k++) {
            tap[k]=quad[k];
            tap[k].u+=shift[j][0]*(1.f/(16*64));
            tap[k].v+=shift[j][1]*(1.f/(16*64));
        }
        dst+=DOTR_EFFECT_QUAD_BYTES;
    }
}
int dotr_homing_finish(dotr_homing_capture_t *s,int status) {
    if(!s || s!=active) return -ESTALE;
    active=NULL;
    if(status || s->error) return status?status:s->error;
    if(s->open || s->span->bytes!=s->start) return -ESTALE;
    uint16_t order[DOTR_HOMING_QUADS];
    dotr_effect_order(s->keys,s->count,order);
    /* All interior draws have key zero and are contiguous. Restore their
     * chronological order while keeping the outer anchors back-to-front. */
    for(unsigned g=0;g<s->groups;g++) {
        unsigned begin=s->begins[g],end=s->ends[g];
        if(begin==end) continue;
        for(unsigned i=0;i<s->count;i++) if(order[i]==end-1) {
            if(end-begin>s->count-i) return -EBADMSG;
            for(unsigned j=begin;j<end;j++) order[i++]=j;
            break;
        }
    }
    uint8_t *kinds=(uint8_t*)s->keys;
    size_t bytes=s->count*DOTR_EFFECT_QUAD_BYTES;
    const size_t cover=sizeof(s->materials->common->invert);
    for(unsigned i=0;i<s->count;i++) {
        kinds[i]=s->kinds[order[i]];
        if(kinds[i]==HIT) bytes+=2*sizeof(pvr_poly_hdr_t)+HIT_TAPS*DOTR_EFFECT_QUAD_BYTES;
        else if(!i || kinds[i-1]!=kinds[i]) bytes+=sizeof(pvr_poly_hdr_t)+(kinds[i]==SUB?2*cover:0);
    }
    if(bytes>s->span->capacity-s->start) return -ENOSPC;
    uint8_t *base=(uint8_t*)s->span->packets+s->start, *dst=base+bytes;
    dotr_effect_permute_quads(base,order,s->count);
    for(unsigned i=s->count;i;) {
        unsigned j=--i,k=kinds[j];
        if(k==SUB && (j+1==s->count || kinds[j+1]!=k)) {
            dst-=cover; memcpy(dst,&s->materials->common->invert,cover);
        }
        dst-=DOTR_EFFECT_QUAD_BYTES; dotr_packet_move(dst,base+j*DOTR_EFFECT_QUAD_BYTES,DOTR_EFFECT_QUAD_BYTES);
        if(k==HIT) {
            const pvr_vertex_t *quad=(const void *)dst;
            dst-=sizeof(pvr_poly_hdr_t);memcpy(dst,&s->materials->hit,sizeof(pvr_poly_hdr_t));
            dst-=sizeof(pvr_poly_hdr_t)+HIT_TAPS*DOTR_EFFECT_QUAD_BYTES;
            hit_coverage(dst,&s->materials->hit_mask,quad);
        } else if(!j || kinds[j-1]!=k) {
            dst-=sizeof(pvr_poly_hdr_t);memcpy(dst,material(s->materials,k),sizeof(pvr_poly_hdr_t));
            if(k==SUB) { dst-=cover; memcpy(dst,&s->materials->common->invert,cover); }
        }
    }
    s->span->bytes+=bytes;return 0;
}
