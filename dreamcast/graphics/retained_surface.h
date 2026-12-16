#ifndef DOTR_RETAINED_SURFACE_H
#define DOTR_RETAINED_SURFACE_H

#include "scene_models.h"
#include <dc/pvr_frustum.h>
#include <errno.h>
#include <string.h>

/* Sky and ground cells span the eye plane. Reject by triangle, not by
 * corner: even three offscreen corners can surround the entire viewport. */
static unsigned surface_outside(const float p[3], const pvr_frustum_t *f) {
    return (p[0]<0) | (p[0]>p[2]*f->right)<<1 |
           (p[1]<0)<<2 | (p[1]>p[2]*f->bottom)<<3 |
           (p[2]<f->w_near)<<4 | (p[2]>f->w_far)<<5;
}

typedef struct {
    pvr_vertex_t *dst;
    size_t used, limit;
    const pvr_poly_hdr_t *active;
} surface_list_t;

typedef void (*dotr_surface_distort_t)(pvr_vertex_t *, const pvr_vertex_t *,
                                       const dotr_model_view_t *, float);

/* Reuse the projection acceptance storage as byte outcodes. The caller
 * must project again before reading accepted[] as bools. */
static inline int dotr_surface_packets(const dotr_model_view_t *v,
        const dotr_practice_model_draw_t *model, retained_model_work_t *project,
        dotr_scene_model_frame_t *frame, bool horizontal_guard, unsigned mask_layers,
        dotr_surface_distort_t distort, float seconds, size_t *mask_corners) {
    const bool mask = mask_layers != 0;
    const bool guard = horizontal_guard && !mask;
    const dotr_retained_field_mesh_t *mesh = &model->mesh;
    const pvr_chunk_model_cache_t *cache = mesh->cache;
    /* Projection already produced (X,Y,W). KOS interpolates before division. */
    pvr_frustum_t f = {.object_to_screen={{1},{0,1},{0,0,0,1},{0,0,1}},
        .right=v->width,.bottom=v->height,
        .w_near=v->near_depth+.01f,.w_far=v->far_depth-.01f};
    if(!(f.w_near>0 && f.w_far>f.w_near && f.right>0 && f.bottom>0)) return -EINVAL;
    unsigned char *codes=(unsigned char *)project->accepted;
    if(mesh->projected_count > project->vertex_capacity) return -ERANGE;
    for(size_t i=0;i<mesh->projected_count;++i) {
        if(!project->accepted[i]) return -EBADMSG;
        const float *p=project->vertices[i].screen;
        if(!__builtin_isfinite(p[0]) || !__builtin_isfinite(p[1]) ||
           !__builtin_isfinite(p[2])) return -EDOM;
        unsigned code=surface_outside(p,&f);
        /* Stonehenge fills the horizontal viewport. Let the tile bins
         * trim modest side overhangs, but preserve exact trivial rejects,
         * the vertical letterbox, depth planes and large-coordinate guard.
         * The reflection mask still needs exact clipped screen UVs. */
        if(guard && (code & 3u) && (p[0] < -f.right*p[2] || p[0] > 2*f.right*p[2]))
            code |= 64u;
        codes[i]=code;
        project->vertices[i].q=0.0f;
    }
    dotr_field_packet_buffer_t *spans[]={&frame->opaque,&frame->cutout,&frame->ordered};
    surface_list_t lists[3]={0};
    for(unsigned i=mask?2:0;i<3;++i) {
        dotr_field_packet_buffer_t *s=spans[i];
        if(!s->packets || s->bytes>s->capacity || (((uintptr_t)s->packets|s->bytes)&31))
            return -EINVAL;
        lists[i].dst=(void *)((uint8_t *)s->packets+s->bytes);
        lists[i].limit=(s->capacity-s->bytes)/sizeof(pvr_vertex_t);
    }
    if(mask) {
        if(!lists[2].limit) return -ENOSPC;
        ++lists[2].dst;
        lists[2].limit=(lists[2].limit-1)/mask_layers;
    }
    for(size_t i=0;i<cache->strip_count;++i) {
        const pvr_chunk_cached_strip_t *strip=&cache->strips[i];
        const uint16_t *idx=cache->source_indices+strip->first_vertex;
        const pvr_poly_hdr_t *header=mask?NULL:model->materials[i];
        unsigned list=mask?PVR_LIST_TR_POLY:header->m0.list_type;
        surface_list_t *out=&lists[list==PVR_LIST_TR_POLY?2:list==PVR_LIST_PT_POLY?1:0];
        for(size_t j=2;j<strip->vertex_count;) {
            unsigned a=codes[idx[j-2]], b=codes[idx[j-1]], c=codes[idx[j]];
            if(a&b&c&63u) { ++j; continue; }
            const unsigned clip_bits=guard ? 124u : 63u;
            bool clip=((a|b|c)&clip_bits)!=0;
            size_t start=j-2, end=j+1;
            if(!clip) {
                /* The previous two indices already have outcodes. Read
                 * only the next corner, even for runs grazing the guard. */
                while(end<strip->vertex_count) {
                    const unsigned d=codes[idx[end]];
                    if((d & clip_bits) || (b & c & d & 3u)) break;
                    b=c;
                    c=d;
                    ++end;
                }
            }
            size_t pad=(!mask && !clip)?start&1u:0;
            size_t count=end-start+pad;
            _Alignas(32) pvr_vertex_t tri[3];
            bool new_header=header!=out->active;
            if(new_header && out->used==out->limit) return -ENOSPC;
            size_t room=out->limit-out->used-new_header;
            if(!clip && count>room) return -ENOSPC;
            pvr_vertex_t *dst=out->dst+out->used+new_header;
            for(size_t n=0;n<count;++n) {
                size_t corner=start+(n<pad?0:n-pad);
                if(clip && (start&1) && n<2) corner=start+1-n;
                const pvr_vertex_t *base=cache->vertices+strip->first_vertex+corner;
                dotr_model_vertex_t *p=&project->vertices[idx[corner]];
                const uint8_t *rgb=p->rgba;
                unsigned alpha=list==PVR_LIST_TR_POLY ? strip->state.diffuse_argb>>24 : rgb[3];
                pvr_vertex_t q={.flags=n+1==count?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                    .x=p->screen[0],.y=p->screen[1],.z=p->screen[2],
                    .argb=(alpha<<24)|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2],
                    .oargb=(base->oargb&0xffffffu)|((255u-p->fog)<<24)};
                if(!mask) { q.u=base->u; q.v=base->v; }
                else if(distort) distort(&q,base,v,seconds);
                if(clip) tri[n]=q;
                else {
                    /* Compact strips share projected indices. Leave X,Y,W
                     * untouched for any later clipped triangle. */
                    if(!p->q) p->q=1.0f/q.z;
                    q.z=p->q;
                    q.x*=q.z;
                    q.y*=q.z;
                    if(mask) { q.u+=q.x; q.v+=q.y; }
                    q.y+=16.0f;
                    dst[n]=q;
                }
            }
            if(clip) {
                pvr_frustum_clip_result_t result;
                if(pvr_frustum_clip_triangle(dst,room,tri,&f,PVR_FRUSTUM_CLIP_ALL,&result)<0)
                    return -errno;
                count=result.output_vertices;
                /* Only interpolate the slope. Reflection lookup uses the
                 * projected edge, before the display inset. */
                for(size_t n=0;n<count;++n) {
                    if(mask) { dst[n].u+=dst[n].x; dst[n].v+=dst[n].y; }
                    dst[n].y+=16.0f;
                }
            }
            if(count && new_header) {
                memcpy(out->dst+out->used++,header,sizeof(*header));
                out->active=header;
            }
            out->used+=count;
            j=end;
        }
    }
    if(mask && lists[2].used) {
        *mask_corners=lists[2].used;
        lists[2].used=1+*mask_corners*mask_layers;
    }
    for(unsigned i=0;i<3;++i) spans[i]->bytes+=lists[i].used*sizeof(pvr_vertex_t);
    return 0;
}

#endif
