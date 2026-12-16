#include "practice_seal.h"
#include "effect_packet_move.h"
#include "duel_fx_ranges.h"
#include "dreamcast/seal_draw.h"
#include <math.h>
/* All draws prepend at order zero and use the same near depth, including
 * the board behind C533's red-only background. */
enum { BOARD518,BOARD533,OUTLINE,BACK,RING,STAR,GLYPH };
static dotr_seal_capture_t *active;

static int header(pvr_poly_hdr_t *out,const pvr_txr_surface_t *s,unsigned backing_w,unsigned backing_h,
                  unsigned offset,unsigned w,unsigned h,bool indexed,bool point) {
    size_t size=backing_w*backing_h*(indexed?1:2);
    if(!s || !s->vram || ((uintptr_t)s->vram & 31) || s->width!=backing_w || s->height!=backing_h ||
       s->format!=(indexed?PVR_TXR_SURFACE_PAL8BPP:PVR_TXR_SURFACE_ARGB1555) ||
       s->layout!=PVR_TXR_SURFACE_TWIDDLED || s->mipmapped || s->byte_size!=size || s->capacity<size ||
       offset+w*h*(indexed?1:2)>size) return -EBADMSG;
    pvr_poly_cxt_t c;
    uint32_t format=pvr_txr_surface_pvr_format(s);
    if(indexed) format|=PVR_TXRFMT_8BPP_PAL(DOTR_DUEL_FX_PALETTE_BANK);
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,format,w,h,(uint8_t*)s->vram+offset,
                     point?PVR_FILTER_NONE:PVR_FILTER_BILINEAR);
    c.txr.env=PVR_TXRENV_MODULATEALPHA; c.txr.uv_clamp=PVR_UVCLAMP_UV;
    c.gen.culling=PVR_CULLING_NONE; c.gen.fog_type=PVR_FOG_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL; c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.blend.src=PVR_BLEND_SRCALPHA; c.blend.dst=PVR_BLEND_ONE;
    pvr_poly_compile(out,&c);
    return 0;
}
int dotr_seal_bind(dotr_seal_materials_t *m,const dotr_duel_panel_frame_t *view) {
    if(!m || !view || !view->glow) return -EINVAL;
    const pvr_txr_surface_t *s=view->glow;
    int rc=header(m->header+BOARD518,s+DOTR_DUEL_GLOW_SEAL_BOARDS,128,128,0,128,64,false,false);
    if(!rc)rc=header(m->header+BOARD533,s+DOTR_DUEL_GLOW_SEAL_BOARDS,128,128,16384,128,64,false,false);
    if(!rc)rc=header(m->header+OUTLINE,s+DOTR_DUEL_GLOW_RADIAL,32,32,0,32,32,true,false);
    if(!rc)rc=header(m->header+BACK,s+DOTR_DUEL_GLOW_SEAL_CELLS,128,64,0,64,64,false,false);
    if(!rc)rc=header(m->header+RING,view->activation_ring,32,64,0,32,64,true,false);
    if(!rc)rc=header(m->header+STAR,s+DOTR_DUEL_GLOW_SLASH,64,64,0,64,64,true,true);
    for(unsigned i=0;!rc && i<16;++i)
        rc=header(m->header+GLYPH+i,s+DOTR_DUEL_GLOW_SEAL_CELLS,128,64,8192+i*512,16,16,false,false);
    return rc;
}

int dotr_seal_begin(dotr_seal_capture_t *s,dotr_field_packet_buffer_t *span,const dotr_seal_materials_t *m,
                    unsigned card,float x,float y) {
    if(!s || !span || !m || !span->packets || (((uintptr_t)span->packets|span->bytes)&31) ||
       span->bytes>span->capacity || (card!=518 && card!=533) || !isfinite(x) || !isfinite(y)) return -EINVAL;
    if(active) return -EBUSY;
    s->materials=m; s->span=span; s->start=span->bytes; s->x=x; s->y=y; s->card=card;
    s->count=0; s->error=0; active=s;
    return 0;
}

void dotr_practice_seal_quad(unsigned mat,unsigned cell,unsigned alpha,const dotr_seal_point_t xy[4]) {
    dotr_seal_capture_t *s=active;
    if(!s || s->error) return;
    if(!xy || alpha>128 || mat>DOTR_SEAL_GLYPH || cell>7 || (mat!=DOTR_SEAL_GLYPH && cell) ||
       (mat==DOTR_SEAL_BACK && s->card!=533)) { s->error=-EBADMSG; return; }
    if(!alpha) return;
    if(s->count==DOTR_SEAL_MAX_QUADS || (s->count+1)*DOTR_EFFECT_QUAD_BYTES>s->span->capacity-s->start) {
        s->error=-ENOSPC;return;
    }
    static const uint8_t ids[]={BOARD518,OUTLINE,BACK,RING,STAR,GLYPH};
    unsigned id=ids[mat];
    if(id==BOARD518) id+=s->card==533;
    if(id==GLYPH) id+=cell+(s->card==533?8:0);
    s->kinds[s->count]=id;
    pvr_vertex_t *dst=(void *)((uint8_t*)s->span->packets+s->start+(s->count++)*DOTR_EFFECT_QUAD_BYTES);
    uint32_t color=(((alpha*255+64)>>7)<<24) | (id==BACK?0xff0000:0xffffff);
    for(unsigned i=0;i<4;i++) {
        float u=(i&1)!=0,v=(i&2)!=0;
        if(mat==DOTR_SEAL_BOARD) { u=!(i&2); v=i&1; } /* LkAssignUV(5) */
        if(mat==DOTR_SEAL_RING) { u=!!(i&2); v=!(i&1); } /* LkAssignUV(2) */
        if(mat==DOTR_SEAL_STAR) { u*=33/64.f; v*=63/64.f; }
        if(mat==DOTR_SEAL_GLYPH) { u*=15/16.f; v*=15/16.f; }
        dst[i]=(pvr_vertex_t){.flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=xy[i].x*0x1p-4f-s->x,.y=xy[i].y*0x1p-4f-s->y,.z=0xffffff*0x1p-24f,
            .u=u,.v=v,.argb=color};
    }
}
int dotr_seal_finish(dotr_seal_capture_t *s,int status) {
    if(!s || active!=s) return -ESTALE;
    active=NULL;
    if(status || s->error) return status?status:s->error;
    if(s->span->bytes!=s->start) return -ESTALE;
    unsigned runs=0;
    for(unsigned i=0;i<s->count;i++) runs+=!i || s->kinds[i]!=s->kinds[i-1];
    size_t bytes=s->count*DOTR_EFFECT_QUAD_BYTES+runs*sizeof(pvr_poly_hdr_t);
    if(bytes>s->span->capacity-s->start) return -ENOSPC;
    uint8_t *base=(uint8_t*)s->span->packets+s->start,*dst=base+bytes;
    for(unsigned i=0;i<s->count/2;i++) {
        uint8_t *a=base+i*DOTR_EFFECT_QUAD_BYTES,*b=base+(s->count-1-i)*DOTR_EFFECT_QUAD_BYTES;
#ifdef __sh__
        dotr_quad_swap(a,b);
#else
        uint8_t temp[DOTR_EFFECT_QUAD_BYTES];
        memcpy(temp,a,sizeof temp);memcpy(a,b,sizeof temp);memcpy(b,temp,sizeof temp);
#endif
    }
    for(unsigned i=0;i<s->count;i++) {
        dst-=DOTR_EFFECT_QUAD_BYTES;
        dotr_packet_move(dst,base+(s->count-1-i)*DOTR_EFFECT_QUAD_BYTES,DOTR_EFFECT_QUAD_BYTES);
        if(i+1==s->count || s->kinds[i]!=s->kinds[i+1]) {
            dst-=sizeof(pvr_poly_hdr_t);
            memcpy(dst,s->materials->header+s->kinds[i],sizeof(pvr_poly_hdr_t));
        }
    }
    s->span->bytes+=bytes;return 0;
}
