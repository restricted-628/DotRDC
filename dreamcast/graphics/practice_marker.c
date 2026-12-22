#include "practice_marker.h"
#include "practice_effect_order.h"
#include "dreamcast/geom_transform.h"
#include <math.h>
#include <sh4der/sh4der_guard.h>

static dotr_practice_marker_t *active;

void dotr_practice_marker_bind(pvr_poly_hdr_t *material) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.shading = PVR_SHADE_GOURAUD;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(material, &c);
}

int dotr_practice_marker_begin(dotr_practice_marker_t *out, dotr_field_packet_buffer_t *span,
                               const pvr_poly_hdr_t *material, float x, float y) {
    if(!out || !span || !span->packets || !material || span->bytes > span->capacity ||
       (((uintptr_t)span->packets | span->bytes) & 31u) || !isfinite(x) || !isfinite(y))
        return -EINVAL;
    if(active) return -EBUSY;
    *out = (dotr_practice_marker_t){.span=span,.material=material,.start=span->bytes,
                                    .origin_x=x,.origin_y=y};
    active = out;
    return 0;
}

void dotr_practice_marker_triangles(const dotr_marker_point_t points[6], const float view[16]) {
    dotr_practice_marker_model(points, view, 128);
}

void dotr_practice_marker_model(const void *points, const float view[16], unsigned alpha) {
    dotr_practice_marker_t *out = active;
    if(!out || out->error) return;
    if(!points || !view || out->invoked || out->span->bytes != out->start) {
        out->error = -EINVAL;
        return;
    }
    out->invoked = true;
    dotr_marker_point_t p[6];
    dotr_geom_transform_points(p, view, points, 6);
    uint16_t keys[2];
    unsigned which[2], count=0;
    for(unsigned t=0;t<2;++t) {
        unsigned k=0;
        for(;k<3;++k) {
            dotr_marker_point_t *v=&p[3*t+k];
            if(!(v->w > 0) || !isfinite(v->w)) break;
            float q=1.0f/v->w;
            float x=v->x*q, y=v->y*q, z=v->z*q;
            if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) break;
            v->x=(int)(x*16)*0x1p-4f - out->origin_x;
            v->y=(int)(y*16)*0x1p-4f - out->origin_y;
            v->z=q;
        }
        if(k!=3) continue;
        /* Grid spacing is 1/16 pixel. Keep even a single grid cell of
         * doubled area. Beyond exact float products, preserve thin slivers. */
        const dotr_marker_point_t *a=&p[3*t], *b=a+1, *c=a+2;
        if(!sh4der_tri_area_px_ok(a->x,a->y,b->x,b->y,c->x,c->y,1.f/256) &&
           shz_fabsf(b->x-a->x)<=256 && shz_fabsf(c->y-a->y)<=256 &&
           shz_fabsf(b->y-a->y)<=256 && shz_fabsf(c->x-a->x)<=256) continue;
        float depth=(p[3*t].w+p[3*t+1].w+p[3*t+2].w)/3.0f;
        keys[count] = depth < DOTR_EFFECT_LAST_OT_KEY ? (unsigned)depth : DOTR_EFFECT_LAST_OT_KEY;
        which[count++]=t;
    }
    if(!count) return;
    size_t bytes=sizeof(pvr_poly_hdr_t)+count*3*sizeof(pvr_vertex_t);
    if(bytes>out->span->capacity-out->start) {
        out->error=-ENOSPC;
        return;
    }
    /* Higher keys first; the later authored triangle wins an equal key. */
    if(count==2 && keys[1]>=keys[0]) { which[0]=1; which[1]=0; }
    uint8_t *base=(uint8_t *)out->span->packets+out->start;
    memcpy(base,out->material,sizeof(*out->material));
    pvr_vertex_t *dst=(void *)(base+sizeof(*out->material));
    static const uint32_t colors[]={0x802020,0x208020,0x202080};
    const uint32_t opacity = (alpha >= 128 ? 255u : alpha * 2u) << 24;
    for(unsigned i=0;i<count;++i) for(unsigned j=0;j<3;++j) {
        const dotr_marker_point_t *v=&p[3*which[i]+j];
        *dst++=(pvr_vertex_t){.flags=j==2?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                              .x=v->x,.y=v->y,.z=v->z,.argb=opacity | colors[j]};
    }
    out->bytes=bytes;
}

int dotr_practice_marker_finish(dotr_practice_marker_t *out, int invocation) {
    if(!out || out!=active) return -ESTALE;
    active=NULL;
    if(invocation<0 || out->error) return invocation<0?invocation:out->error;
    if(out->span->bytes!=out->start) return -ESTALE;
    out->span->bytes+=out->bytes;
    return 0;
}
