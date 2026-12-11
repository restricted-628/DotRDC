#include "b023_material.h"
#include <errno.h>
#include <math.h>

_Static_assert(sizeof(dotr_b023_packet_t)==96,"one sprite header and vertex record");

int dotr_b023_bind(dotr_b023_material_t *m,const pvr_txr_surface_t *s,unsigned bank,
                   const uint32_t palette[256]) {
    if(!m || !s || !palette || bank>=4) return -EINVAL;
    if(!s->vram || ((uintptr_t)s->vram&31) || s->width!=128 || s->height!=64 ||
       s->byte_size!=8192 || s->capacity<s->byte_size || s->format!=PVR_TXR_SURFACE_PAL8BPP ||
       s->layout!=PVR_TXR_SURFACE_TWIDDLED || s->mipmapped) return -EBADMSG;
    /* The source's vertex gain can exceed unity but its texture alpha
     * cannot exceed 60/128. Put the extra gain in the texture instead
     * of clipping the fade at 128. Reject any unsupported palette. */
    for(unsigned i=0;i<256;++i) if((palette[i]>>24)>120) return -EBADMSG;
    const unsigned format=pvr_txr_surface_pvr_format(s);
    if(format==UINT32_MAX) return -EBADMSG;
    for(unsigned i=0;i<256;++i) {
        unsigned a=((palette[i]>>24)*128+127)/255;
        m->palette[i]=(palette[i]&0xffffffu)|(((a*65025u+8192)/16384)<<24);
    }
    for(unsigned i=0;i<8;++i) {
        unsigned offset=1024*((i&3u)*2+(i>>2));
        pvr_sprite_cxt_t c;
        pvr_sprite_cxt_txr(&c,PVR_LIST_TR_POLY,format|PVR_TXRFMT_8BPP_PAL(bank),32,32,
                           (uint8_t *)s->vram+offset,PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;
        c.gen.fog_type=PVR_FOG_DISABLE;
        c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.blend.src=PVR_BLEND_SRCALPHA;
        c.blend.dst=PVR_BLEND_INVSRCALPHA;
        c.txr.env=PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp=PVR_UVCLAMP_UV;
        pvr_sprite_compile(&m->cell[i],&c);
    }
    return 0;
}

int dotr_b023_packet(const dotr_b023_material_t *m,const dotr_battle_gust_quad_t *q,
                     float x,float y,dotr_b023_packet_t *out) {
    if(!m || !q || !out || !isfinite(x) || !isfinite(y) || q->cell>=8 ||
       !q->depth24 || q->depth24>0xffffff || q->rgba[0]>128 || q->rgba[1]>128 ||
       q->rgba[2]>128) return -EINVAL;
    const float z=q->depth24*0x1p-24f;
    /* TA wants perimeter order; source UV order is a four-corner strip. */
#define X(i) (q->xy[i][0]*0x1p-4f-x)
#define Y(i) (q->xy[i][1]*0x1p-4f-y)
    out->header=m->cell[q->cell];
    out->header.argb=((unsigned)q->rgba[3]<<24) |
                     (((q->rgba[0]*255u+64)>>7)<<16) |
                     (((q->rgba[1]*255u+64)>>7)<<8) | ((q->rgba[2]*255u+64)>>7);
    out->sprite=(pvr_sprite_txr_t){.flags=PVR_CMD_VERTEX_EOL,
        .ax=X(2),.ay=Y(2),.az=z,.bx=X(0),.by=Y(0),.bz=z,
        .cx=X(1),.cy=Y(1),.cz=z,.dx=X(3),.dy=Y(3),
        .auv=PVR_PACK_16BIT_UV(0.0f,1.0f),.buv=PVR_PACK_16BIT_UV(0.0f,0.0f),
        .cuv=PVR_PACK_16BIT_UV(1.0f,0.0f)};
#undef X
#undef Y
    return 0;
}
