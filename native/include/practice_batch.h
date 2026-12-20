#ifndef DOTR_PRACTICE_BATCH_H
#define DOTR_PRACTICE_BATCH_H
#include "dotrdc_prefetch.h"
#include <dc/pvr_chunk_cache.h>
#include <dc/sh4zam.h>
#include <errno.h>
#include "renderer_color.h"
#include <string.h>

enum { PRACTICE_OPAQUE, PRACTICE_CUTOUT, PRACTICE_BLEND, PRACTICE_PASS_COUNT };
/* The KOS host-test PVR shim omits the TA command masks. */
#ifdef PVR_TA_CMD_SHADE
enum { PRACTICE_GOURAUD_BIT = PVR_TA_CMD_SHADE };
#else
enum { PRACTICE_GOURAUD_BIT = 1u << 1 };
#endif
_Static_assert(sizeof(matrix_t)==sizeof(shz_mat4x4_t),"batch matrix layout");
#if SHZ_BACKEND == SHZ_SH4
_Static_assert(_Alignof(matrix_t)>=_Alignof(shz_mat4x4_t),"batch matrix alignment");
#endif
static inline pvr_list_t practice_pass_list(unsigned pass) {
    const pvr_list_t lists[3]={PVR_LIST_OP_POLY,PVR_LIST_PT_POLY,PVR_LIST_TR_POLY};
    return lists[pass];
}
static inline unsigned practice_material_key(unsigned texture, unsigned strip_flags) {
    return (texture << 1) | !!(strip_flags & PVR_CHUNK_STRIP_FLAT_SHADED);
}

static inline void practice_material_header(pvr_poly_hdr_t *destination,
    const pvr_poly_hdr_t *headers, unsigned material) {
    *destination = headers[material >> 1];
    if(material & 1u) destination->cmd &= ~PRACTICE_GOURAUD_BIT;
}

/* Application draw plan, prepared only from a successfully admitted KOS cache.
 * Preserve source strip order within each PVR list, including translucent
 * order. Headers use the current VRAM bindings, never saved addresses.
 * Callers admit either rest bounds or fresh deformation bounds before using
 * this projection path; topology and source-index mappings stay immutable. */
typedef struct {
    size_t first, count;
    unsigned material;
} practice_batch_span_t;
typedef struct {
    const pvr_chunk_model_cache_t *cache;
    practice_batch_span_t *spans;
    size_t start[3], count[3], capacity,projection_capacity;
} practice_batch_t;
/* Shared high-water scratch, never retained by a model or the TA. A new
 * generation for every draw separates poses, instances, cameras and lists.
 * Only XYZ/reciprocal-W are reused; corner UV/color/EOL remain independent. */
typedef struct {float x,y,z;uint32_t generation;} practice_projected_t;
typedef struct {
    practice_projected_t *vertices;
    size_t capacity,transforms;
    uint32_t generation;
    /* Fixed on-chip working set. Collisions recompute a vertex; they never
     * change topology, corners, output order, or the source-index contract. */
    bool bounded;
} practice_projection_workspace_t;
static inline void practice_projection_clear(practice_projection_workspace_t *reuse) {
    if(reuse->bounded) {
        /* OCRAM must receive ordinary CPU stores, never a libc fast-clear
         * path that may use cache allocation or store queues. Only tags need
         * initialization; coordinates are unreadable until their tag matches. */
        volatile practice_projected_t *v=reuse->vertices;
        for(size_t i=0;i<reuse->capacity;++i)v[i].generation=0;
    } else memset(reuse->vertices,0,reuse->capacity*sizeof(*reuse->vertices));
}

static inline int practice_batch_prepare(practice_batch_t *batch,
    const pvr_chunk_cache_draw_t *draw, practice_batch_span_t *spans,
    size_t span_capacity, unsigned texture_count) {
    if(!batch || !draw || !spans || span_capacity < draw->cache.strip_count) {
        errno=EINVAL;return -1;
    }
    practice_batch_t result={.cache=&draw->cache,.spans=spans};
    size_t cursor=0;
    for(unsigned pass=0;pass<3;++pass) {
        size_t packets=0;unsigned material=~0u;result.start[pass]=cursor;
        for(size_t i=0;i<draw->cache.strip_count;++i) {
            const pvr_chunk_cached_strip_t *s=&draw->cache.strips[i];
            pvr_list_t list;
            if(pvr_chunk_render_state_list(&s->state,&list)<0)return -1;
            if(list!=practice_pass_list(pass))continue;
            if(!(s->state.present&PVR_CHUNK_RENDER_TEXTURE) ||
               s->state.texture.identifier>=texture_count) {errno=EINVAL;return -1;}
            unsigned next_material=practice_material_key(s->state.texture.identifier,s->state.strip_flags);
            spans[cursor++]=(practice_batch_span_t){s->first_vertex,s->vertex_count,next_material};
            for(size_t j=0;j<s->vertex_count;++j) {
                size_t required=(size_t)draw->cache.source_indices[s->first_vertex+j]+1;
                if(required>result.projection_capacity)result.projection_capacity=required;
            }
            /* The native emitter changes headers only at material switches;
             * do not reserve another header for every inherited strip. */
            packets+=s->vertex_count+(material!=next_material);
            material=next_material;
        }
        result.count[pass]=cursor-result.start[pass];
        if(packets>result.capacity)result.capacity=packets;
    }
    if(cursor!=draw->cache.strip_count) {errno=ENOTSUP;return -1;}
    *batch=result;return 0;
}

static inline int practice_batch_project_effects_reuse(const practice_batch_t *batch,
    unsigned pass,const matrix_t *matrix,const pvr_poly_hdr_t *headers,
    pvr_vertex_t *packets,size_t capacity,size_t *packet_count,size_t *vertices,
    const pvr_deform_vertex_t *positions,practice_projection_workspace_t *reuse,const uint32_t *colors,const uint8_t *shade) {
    if(!batch || !batch->cache || pass>2 || !matrix || !headers || !packets ||
       ((uintptr_t)packets&31u) || capacity<batch->capacity) {errno=EINVAL;return -1;}
    if(reuse) {
        if(!reuse->vertices||!reuse->capacity||
           (reuse->bounded?(reuse->capacity>65536||(reuse->capacity&(reuse->capacity-1))):
            reuse->capacity<batch->projection_capacity)) {errno=EINVAL;return -1;}
        if(!++reuse->generation||(reuse->bounded&&reuse->generation>65535)) {
            practice_projection_clear(reuse);reuse->generation=1;
        }
        reuse->transforms=0;
    }
    /* Compatible storage; avoid copying a matrix for each projected batch.
     * This helper retains its caller's XMTRX across the whole batch. */
    shz_mat4x4_t saved;
    shz_xmtrx_store_4x4(&saved);
#if SHZ_BACKEND == SHZ_SH4
    shz_xmtrx_load_4x4((const shz_mat4x4_t *)matrix);
#else
    shz_xmtrx_load_unaligned_4x4((const float *)matrix);
#endif
    size_t cursor=0,vertex_count=0;unsigned material=~0u;
    for(size_t i=0;i<batch->count[pass];++i) {
        const practice_batch_span_t *s=&batch->spans[batch->start[pass]+i];
        if(material!=s->material) {
            pvr_poly_hdr_t header;
            practice_material_header(&header,headers,s->material);
            memcpy(packets+cursor++,&header,sizeof(header));
            material=s->material;
        }
        for(size_t j=0;j<s->count;++j) {
            /* Two admitted corners ahead; never prefetch SQ output or VRAM. */
            if(j+2<s->count) {
                size_t next=s->first+j+2;
                unsigned source_next=batch->cache->source_indices[next];
                const pvr_deform_vertex_t *ahead=positions?&positions[source_next]:&batch->cache->deform_vertices[next];
                dotrdc_prefetch(ahead,sizeof(*ahead),0);
                dotrdc_prefetch(&batch->cache->vertices[next],sizeof(pvr_vertex_t),0);
            }
            size_t index=s->first+j;
            unsigned source=batch->cache->source_indices[index];
            const pvr_deform_vertex_t *v=positions?&positions[source]:&batch->cache->deform_vertices[index];
            pvr_vertex_t *out=packets+cursor++;
            *out=batch->cache->vertices[index];
            if(colors)out->argb=(out->argb&0xff000000u)|(colors[source]&0xffffffu);
            if(shade)out->argb=dotrdc_effect_color(out->argb,shade[source]);
            practice_projected_t *cached=reuse?&reuse->vertices[reuse->bounded?source&(reuse->capacity-1):source]:NULL;
            uint32_t tag=reuse?(reuse->bounded?(reuse->generation<<16)|source:reuse->generation):0;
            if(cached&&cached->generation==tag) {
                out->x=cached->x;out->y=cached->y;out->z=cached->z;continue;
            }
            shz_vec4_t p=shz_xmtrx_transform_vec4(shz_vec4_init(v->position.x,v->position.y,v->position.z,1.0f));
            /* Whole-mesh frustum admission proves positive W >= near plane.
             * Cache admission already checked finite immutable positions. */
            float reciprocal=1.0f/p.w;
            out->x=p.x*reciprocal;out->y=p.y*reciprocal;out->z=reciprocal;
            if(cached) {
                *cached=(practice_projected_t){out->x,out->y,out->z,tag};++reuse->transforms;
            }
        }
        vertex_count+=s->count;
    }
    shz_xmtrx_load_4x4(&saved);
    *packet_count=cursor;*vertices=vertex_count;return 0;
}
static inline int practice_batch_project_lit_reuse(const practice_batch_t *batch,
    unsigned pass,const matrix_t *matrix,const pvr_poly_hdr_t *headers,
    pvr_vertex_t *packets,size_t capacity,size_t *packet_count,size_t *vertices,
    const pvr_deform_vertex_t *positions,practice_projection_workspace_t *reuse,const uint32_t *colors) {
    return practice_batch_project_effects_reuse(batch,pass,matrix,headers,packets,capacity,
        packet_count,vertices,positions,reuse,colors,NULL);
}
static inline int practice_batch_project_positions_reuse(const practice_batch_t *batch,
    unsigned pass,const matrix_t *matrix,const pvr_poly_hdr_t *headers,
    pvr_vertex_t *packets,size_t capacity,size_t *packet_count,size_t *vertices,
    const pvr_deform_vertex_t *positions,practice_projection_workspace_t *reuse) {
    return practice_batch_project_lit_reuse(batch,pass,matrix,headers,packets,capacity,
        packet_count,vertices,positions,reuse,NULL);
}
/* Reference path and allocation-failure fallback. Reuse is admitted only for
 * the application's default cache build (no per-corner position callback),
 * or positions explicitly indexed by source vertex as in native skinning. */
static inline int practice_batch_project_positions(const practice_batch_t *batch,
    unsigned pass,const matrix_t *matrix,const pvr_poly_hdr_t *headers,
    pvr_vertex_t *packets,size_t capacity,size_t *packet_count,size_t *vertices,
    const pvr_deform_vertex_t *positions) {
    return practice_batch_project_positions_reuse(batch,pass,matrix,headers,packets,capacity,
        packet_count,vertices,positions,NULL);
}
static inline int practice_batch_project(const practice_batch_t *batch,
    unsigned pass,const matrix_t *matrix,const pvr_poly_hdr_t *headers,
    pvr_vertex_t *packets,size_t capacity,size_t *packet_count,size_t *vertices) {
    return practice_batch_project_positions(batch,pass,matrix,headers,packets,capacity,packet_count,vertices,NULL);
}
#endif
