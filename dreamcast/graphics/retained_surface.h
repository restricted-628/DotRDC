#ifndef DOTR_RETAINED_SURFACE_H
#define DOTR_RETAINED_SURFACE_H

#include "scene_models.h"
#include <dc/pvr_frustum.h>
#include <errno.h>
#include <string.h>

typedef struct {
    pvr_vertex_t *dst;
    size_t used, limit;
    const pvr_poly_hdr_t *active;
} surface_list_t;

typedef void (*dotr_surface_distort_t)(pvr_vertex_t *, const pvr_vertex_t *,
                                       const dotr_model_view_t *, float);

/* A visible Stonehenge run already passed the strip and buffer checks.
 * Write its TA records in place. Keep homogeneous coordinates for adjoining
 * clipped faces, divisor per shared index, and UVs per corner (sky seam). */
static inline void surface_write_run(pvr_vertex_t *dst, const pvr_vertex_t *base,
                                    const uint16_t *indices, dotr_model_vertex_t *vertices,
                                    size_t count, size_t pad, float viewport_y) {
    pvr_vertex_t *first = dst + pad;
    pvr_vertex_t *out = first;
    for(size_t i = 0; i < count; ++i, ++out) {
        dotr_model_vertex_t *p = vertices + indices[i];
        if(!p->q)
            p->q = 1.0f / p->screen[2];
        out->flags = PVR_CMD_VERTEX;
        out->x = p->screen[0] * p->q;
        out->y = p->screen[1] * p->q + viewport_y;
        out->z = p->q;
        out->u = base[i].u;
        out->v = base[i].v;
        /* The SH-4 sees RGBA bytes as ABGR. Swap the two outer RGB
         * lanes once per corner and keep the material alpha intact. */
        _Static_assert(offsetof(dotr_model_vertex_t, rgba) % 4 == 0 &&
                       _Alignof(dotr_model_vertex_t) >= 4, "aligned projected color");
        uint32_t color;
        __builtin_memcpy(&color, __builtin_assume_aligned(p->rgba, 4), sizeof(color));
        uint32_t swap = (color ^ (color >> 16)) & 255u;
        out->argb = color ^ swap ^ (swap << 16);
        out->oargb = (base[i].oargb & 0xffffffu) | ((255u-p->fog)<<24);
    }
    if(pad)
        *dst = *first;
    out[-1].flags = PVR_CMD_VERTEX_EOL;
}

/* Reuse the projection acceptance storage as byte outcodes. The caller
 * must project again before reading accepted[] as bools. */
static inline int dotr_surface_packets_at(const dotr_model_view_t *v,
        const dotr_practice_model_draw_t *model, retained_model_work_t *project,
        dotr_scene_model_frame_t *frame, bool horizontal_guard, unsigned mask_layers,
        dotr_surface_distort_t distort, float seconds, size_t *mask_corners, float border, float viewport_y,
        bool vertical_guard) {
    const bool mask = mask_layers != 0;
    const bool guard = horizontal_guard && !mask;
    /* Arena views end at either the render target or the opaque letterbox.
     * The PVR can crop moderate overhang. Still clip near/far crossings
     * and large projections before division. Water masks keep all planes. */
    const unsigned clip_bits = !guard ? 63u : vertical_guard ? 112u : 124u;
    const dotr_retained_field_mesh_t *mesh = &model->mesh;
    const pvr_chunk_model_cache_t *cache = mesh->cache;
    /* Projection already produced (X,Y,W). KOS interpolates before division. */
    pvr_frustum_t f = {.object_to_screen={{1},{0,1},{0,0,0,1},{0,0,1}},
        .right=v->width,.top=-border,.bottom=v->height+border,
        .w_near=v->near_depth+.01f,.w_far=v->far_depth-.01f};
    if(!(f.w_near>0 && f.w_far>f.w_near && f.right>0 && f.bottom>0)) return -EINVAL;
    unsigned char *codes=(unsigned char *)project->accepted;
    if(mesh->projected_count > project->vertex_capacity) return -ERANGE;
    unsigned any=0, common=63;
    if(project->surface.ready) {
        if(!guard) return -EINVAL;
        any = project->surface.any;
        common = project->surface.common;
    } else {
        const dotr_surface_planes_t planes = {f.right, f.bottom, f.w_near, f.w_far};
        for(size_t i=0;i<mesh->projected_count;++i) {
            if(!project->accepted[i]) return -EBADMSG;
            const float *p=project->vertices[i].screen;
            unsigned code=dotr_surface_code(p,&planes,guard);
            /* The duel sky extends through both display margins. Use
             * the same top plane for trivial rejection and clipping. */
            if(border) code=(code&~4u) | ((p[1]<p[2]*f.top)<<2);
            codes[i]=code;
            common &= code;
            any |= code;
            project->vertices[i].q=0.0f;
        }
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
    /* A moving camera invalidates the prior packet offsets. Classify
     * the whole projected mesh once, not each strip of an interior mesh.
     * A shared outside plane is required for a whole-mesh rejection. */
    if(common) return 0;
    for(size_t i=0;i<cache->strip_count;++i) {
        const pvr_chunk_cached_strip_t *strip=&cache->strips[i];
        const uint16_t *idx=cache->source_indices+strip->first_vertex;
        const pvr_poly_hdr_t *header=mask?NULL:model->materials[i];
        unsigned list=mask?PVR_LIST_TR_POLY:header->m0.list_type;
        surface_list_t *out=&lists[list==PVR_LIST_TR_POLY?2:list==PVR_LIST_PT_POLY?1:0];
        if(!any && !mask && list!=PVR_LIST_TR_POLY && strip->vertex_count>=3) {
            const size_t n=strip->vertex_count, add=header!=out->active;
            if(n+add>out->limit-out->used) return -ENOSPC;
            if(add) {
                memcpy(out->dst+out->used++,header,sizeof(*header));
                out->active=header;
            }
            surface_write_run(out->dst+out->used,cache->vertices+strip->first_vertex,
                              idx,project->vertices,n,0,viewport_y);
            out->used+=n;
            continue;
        }
        for(size_t j=2;j<strip->vertex_count;) {
            /* A fully inside cooked box omits the per-vertex outcodes.
             * Ordered and mask strips also consume that classification. */
            unsigned a=0, b=0, c=0;
            if(any) {
                a=codes[idx[j-2]];
                b=codes[idx[j-1]];
                c=codes[idx[j]];
                /* Keep the shared edge while crossing rejected faces.
                 * j stays relative to the original strip for parity. */
                while(a & b & c & 63u) {
                    if(++j == strip->vertex_count) break;
                    a=b;
                    b=c;
                    c=codes[idx[j]];
                }
                if(j == strip->vertex_count) break;
            }
            bool clip=((a|b|c)&clip_bits)!=0;
            size_t start=j-2, end=j+1;
            if(!any) end=strip->vertex_count;
            else if(!clip) {
                /* The previous two indices already have outcodes. Read
                 * only the next corner, even for runs grazing the guard. */
                while(end<strip->vertex_count) {
                    const unsigned d=codes[idx[end]];
                    if((d & clip_bits) || (b & c & d & 15u)) break;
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
            if(!mask && !clip && list != PVR_LIST_TR_POLY) {
                surface_write_run(dst,cache->vertices+strip->first_vertex+start,
                                  idx+start,project->vertices,end-start,pad,viewport_y);
            } else for(size_t n=0;n<count;++n) {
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
                    q.y+=viewport_y;
                    dst[n]=q;
                }
            }
            if(clip) {
                pvr_frustum_clip_result_t result;
                /* The clipper copies unselected attributes from an endpoint.
                 * Flat color and fog need no per-channel edge interpolation. */
                unsigned attributes = PVR_FRUSTUM_CLIP_ALL;
                if(guard) {
                    if(tri[0].argb == tri[1].argb && tri[0].argb == tri[2].argb)
                        attributes &= ~PVR_FRUSTUM_CLIP_ARGB;
                    if(tri[0].oargb == tri[1].oargb && tri[0].oargb == tri[2].oargb)
                        attributes &= ~PVR_FRUSTUM_CLIP_OARGB;
                }
                if(pvr_frustum_clip_triangle(dst,room,tri,&f,attributes,&result)<0)
                    return -errno;
                count=result.output_vertices;
                /* Only interpolate the slope. Reflection lookup uses the
                 * projected edge, before the display inset. */
                for(size_t n=0;n<count;++n) {
                    if(mask) { dst[n].u+=dst[n].x; dst[n].v+=dst[n].y; }
                    dst[n].y+=viewport_y;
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

static inline int dotr_surface_packets_in_view(const dotr_model_view_t *v,
        const dotr_practice_model_draw_t *model, retained_model_work_t *project,
        dotr_scene_model_frame_t *frame, bool horizontal_guard, unsigned mask_layers,
        dotr_surface_distort_t distort, float seconds, size_t *mask_corners, float border) {
    return dotr_surface_packets_at(v, model, project, frame, horizontal_guard, mask_layers,
                                   distort, seconds, mask_corners, border, 16.0f, false);
}

static inline int dotr_surface_packets(const dotr_model_view_t *v,
        const dotr_practice_model_draw_t *model, retained_model_work_t *project,
        dotr_scene_model_frame_t *frame, bool horizontal_guard, unsigned mask_layers,
        dotr_surface_distort_t distort, float seconds, size_t *mask_corners) {
    return dotr_surface_packets_in_view(v, model, project, frame, horizontal_guard, mask_layers,
                                        distort, seconds, mask_corners, 0.f);
}

#endif
