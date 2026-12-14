#include "battle_sea.h"
#include <dc/pvr_frustum.h>
#include <errno.h>
#include <string.h>

typedef struct {
    dotr_battle_sea_t *sea;
    const dotr_scene_models_t *models;
    float seconds;
} sea_context_t;

/* Slot 15 is the animated Compact surface. Use its original XZ coordinates
 * for wave phase, not the camera's plane corners or the repeated strip UVs.
 * Bending the lookup instead of moving the mesh preserves shore coverage. */
static void distort(pvr_vertex_t *packet, const pvr_vertex_t *base,
                    const dotr_model_view_t *view, float seconds) {
    static const sh4der_water_wave_t waves[] = {
        {0.8f, 0.6f, 4.0f, 1080.0f, 90.0f, 0.0f, 1},
        {-0.6f, 0.8f, 2.5f, 760.0f, 65.0f, 1.2f, 1},
    };
    sh4der_water_surface_t s =
        sh4der_water_sample(waves, 2, base->x, base->z, seconds, 160.0f, 0, 1);
    const float (*m)[4] = view->world_to_view;
    packet->u += 96.0f * (s.dx * m[0][0] + s.dz * m[2][0]);
    packet->v += 96.0f * (s.dx * m[0][1] + s.dz * m[2][1]);
}

/* Sky and ocean cells span the eye plane. Reject by triangle, not by
 * corner: even three offscreen corners can surround the entire viewport. */
static unsigned outside(const float p[3], const pvr_frustum_t *f) {
    return (p[0]<0) | (p[0]>p[2]*f->right)<<1 |
           (p[1]<0)<<2 | (p[1]>p[2]*f->bottom)<<3 |
           (p[2]<f->w_near)<<4 | (p[2]>f->w_far)<<5;
}

typedef struct {
    pvr_vertex_t *dst;
    size_t used, limit;
    const pvr_poly_hdr_t *active;
} surface_list_t;

static int surface_packets(sea_context_t *ctx, const dotr_practice_draw_view_t *view,
                           const dotr_practice_model_draw_t *model,
                           dotr_scene_model_frame_t *frame, bool mask) {
    dotr_battle_sea_t *sea = ctx->sea;
    const dotr_retained_field_mesh_t *mesh = &model->mesh;
    const pvr_chunk_model_cache_t *cache = mesh->cache;
    const retained_model_work_t *project = &ctx->models->work->project;
    const dotr_model_view_t *v = &view->view;
    /* Projection already produced (X,Y,W). KOS interpolates before division. */
    pvr_frustum_t f = {.object_to_screen={{1},{0,1},{0,0,0,1},{0,0,1}},
        .right=v->width,.bottom=v->height,
        .w_near=v->near_depth+.01f,.w_far=v->far_depth-.01f};
    if(!(f.w_near>0 && f.w_far>f.w_near && f.right>0 && f.bottom>0)) return -EINVAL;
    uint8_t codes[256];
    if(mesh->projected_count > sizeof codes) return -ERANGE;
    for(size_t i=0;i<mesh->projected_count;++i) {
        if(!project->accepted[i]) return -EBADMSG;
        const float *p=project->vertices[i].screen;
        if(!__builtin_isfinite(p[0]) || !__builtin_isfinite(p[1]) ||
           !__builtin_isfinite(p[2])) return -EDOM;
        codes[i]=outside(p,&f);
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
        lists[2].limit=(lists[2].limit-1)/sea->layers;
    }
    for(size_t i=0;i<cache->strip_count;++i) {
        const pvr_chunk_cached_strip_t *strip=&cache->strips[i];
        const uint16_t *idx=cache->source_indices+strip->first_vertex;
        const pvr_poly_hdr_t *header=mask?NULL:model->materials[i];
        unsigned list=mask?PVR_LIST_TR_POLY:header->m0.list_type;
        surface_list_t *out=&lists[list==PVR_LIST_TR_POLY?2:list==PVR_LIST_PT_POLY?1:0];
        for(size_t j=2;j<strip->vertex_count;) {
            unsigned a=codes[idx[j-2]], b=codes[idx[j-1]], c=codes[idx[j]];
            if(a&b&c) { ++j; continue; }
            bool clip=(a|b|c)!=0;
            size_t start=j-2, end=j+1;
            if(!clip)
                while(end<strip->vertex_count && !codes[idx[end]]) ++end;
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
                const dotr_model_vertex_t *p=&project->vertices[idx[corner]];
                const uint8_t *rgb=p->rgba;
                unsigned alpha=list==PVR_LIST_TR_POLY ? strip->state.diffuse_argb>>24 : rgb[3];
                pvr_vertex_t q={.flags=n+1==count?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                    .x=p->screen[0],.y=p->screen[1],.z=p->screen[2],
                    .argb=(alpha<<24)|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2],
                    .oargb=(base->oargb&0xffffffu)|((255u-p->fog)<<24)};
                if(!mask) { q.u=base->u; q.v=base->v; }
                else if(sea->layers==1) distort(&q,base,v,ctx->seconds);
                if(clip) tri[n]=q;
                else {
                    q.z=1.0f/q.z;
                    q.x*=q.z;
                    q.y*=q.z;
                    dst[n]=q;
                }
            }
            if(clip) {
                pvr_frustum_clip_result_t result;
                if(pvr_frustum_clip_triangle(dst,room,tri,&f,PVR_FRUSTUM_CLIP_ALL,&result)<0)
                    return -errno;
                count=result.output_vertices;
            }
            if(count && new_header) {
                memcpy(out->dst+out->used++,header,sizeof(*header));
                out->active=header;
            }
            for(size_t n=0;n<count;++n) {
                /* Only interpolate the slope. Reflection lookup itself is
                 * screen-relative and must use the newly projected edge. */
                if(mask) { dst[n].u+=dst[n].x; dst[n].v+=dst[n].y; }
                dst[n].y+=16.0f;
            }
            out->used+=count;
            j=end;
        }
    }
    if(mask && lists[2].used) {
        sea->offset=frame->ordered.bytes;
        sea->corners=lists[2].used;
        lists[2].used=1+sea->corners*sea->layers;
    }
    for(unsigned i=0;i<3;++i) spans[i]->bytes+=lists[i].used*sizeof(pvr_vertex_t);
    return 0;
}

static int water(void *arg, const dotr_stage_draw_t *draw, const dotr_practice_draw_view_t *view,
                 dotr_scene_model_frame_t *frame) {
    sea_context_t *ctx=arg;
    dotr_battle_sea_t *sea=ctx->sea;
    bool mask=draw->kind==DOTR_STAGE_MIRROR;
    if(mask) {
        if(draw->slot!=15 || !draw->mirror) return -ENOTSUP;
        if(sea->mirror.count) return -EALREADY;
        sea->mirror=*draw->mirror;
        sea->camera=*view;
        sea->ring=ctx->models->slots[7];
        sea->ship=ctx->models->slots[16];
    } else if(draw->kind!=DOTR_STAGE_MODEL || draw->position || draw->rotation || draw->scale ||
              (draw->slot!=8 && draw->slot!=10 && draw->slot!=15)) return -ENOTSUP;
    const dotr_practice_model_draw_t *model=ctx->models->slots[draw->slot];
    if(!model || !model->asset || model->asset->slot!=draw->slot) return -ESTALE;
    dotr_practice_model_work_t *work=ctx->models->work;
    dotr_retained_draw_inputs_t input;
    dotr_practice_model_state_t state;
    if(!(mask ? dotr_szmodel_capture_retained_shot(draw->slot,&input,&model->source)
              : dotr_szmodel_capture_retained_draw(draw->slot,&input,&model->source))) return -ENODATA;
    int rc=dotr_practice_model_prepare(&state,model,view,work,&input);
    if(rc) return rc;
    state.homogeneous=true;
    rc=dotr_practice_model_project(&state,view,NULL,NULL,work);
    if(rc<=0) return rc;
    size_t before=frame->opaque.bytes+frame->cutout.bytes+frame->ordered.bytes;
    rc=surface_packets(ctx,view,model,frame,mask);
    if(rc || mask || before==frame->opaque.bytes+frame->cutout.bytes+frame->ordered.bytes) return rc;
    const dotr_practice_light_state_t *light=&state.lighting.light;
    if(light->depth_fog || light->height_fog) {
        if(frame->has_fog && memcmp(frame->fog_rgba,light->fog_rgba,3)) return -ENOTSUP;
        memcpy(frame->fog_rgba,light->fog_rgba,sizeof(frame->fog_rgba));
        frame->has_fog=true;
    }
    return 0;
}

int dotr_battle_sea_begin(dotr_battle_sea_t *sea, const dotr_battle_fields_t *owner,
                          uint32_t lease, dotr_practice_model_work_t *work,
                          const dotr_scene_model_frame_t *frame,
                          dotr_sea_style_t style, float seconds) {
    extern int battleLoadedStage;
    if(!sea || !frame || !work || !__builtin_isfinite(seconds) ||
       (style != DOTR_SEA_FIVE_LAYERS && style != DOTR_SEA_WAVES)) return -EINVAL;
    if(sea->ready) return -EBUSY;
    if(battleLoadedStage != 4) return -ESTALE;
    dotr_scene_models_t models;
    int rc = dotr_battle_fields_scene(owner, lease, &models);
    if(rc) return rc;
    if(!models.slots[15] || !models.slots[15]->asset || models.slots[15]->asset->slot != 15)
        return -ESTALE;
    *sea = (dotr_battle_sea_t){.pending=*frame, .layers=style == DOTR_SEA_WAVES ? 1 : 5};
    sea_context_t ctx = {sea, &models, seconds};
    models.work = work;
    models.special = water;
    models.surface_slots = (1u<<8) | (1u<<10) | (1u<<15);
    models.context = &ctx;
    rc = dotr_scene_capture_battle(&sea->pending, &models);
    if(rc) return rc;
    sea->ready = true;
    return sea->corners != 0;
}

/* The original horizontal reversal spans [-6,646], with the lower edge
 * stretched independently. A one-sample approximation uses the centroid
 * of the five source-over contributions, not their unweighted average. */
static void finish_mask(const dotr_battle_sea_t *sea, const float uv[4]) {
    pvr_vertex_t *vertices = (void *)((uint8_t *)sea->pending.ordered.packets + sea->offset + 32);
    float du = -uv[2] / 652.0f, sum = 0, u = 0, dv = 0;
    /* Go backwards: layer zero holds the unmodified projection until last. */
    for(int i = 4; i >= 0; --i) {
        float a = sea->mirror.layer[i].opacity / 128.0f;
        float x = uv[0] - du * (646.0f + sea->mirror.layer[i].x_offset);
        float sy = uv[3] / (460.0f + sea->mirror.layer[i].bottom_offset);
        if(sea->layers == 1) {
            float w = (1.0f - sum) * a;
            sum += w;
            u += w * x;
            dv += w * sy;
            if(i) continue;
            x = u / sum;
            sy = dv / sum;
            a = sum;
        }
        uint32_t white = (uint32_t)(255 * a + 0.5f) << 24 | 0xffffffu;
        for(size_t j = 0; j < sea->corners; ++j) {
            pvr_vertex_t p = vertices[j];
            p.u = x + du * p.u;
            p.v = uv[1] + sy * (p.v + 6.0f);
            p.argb = white;
            vertices[i * sea->corners + j] = p;
        }
    }
}

int dotr_battle_sea_finish(dotr_battle_sea_t *sea, dotr_scene_model_frame_t *frame,
                           const sh4der_kos_trail_history_t *history,
                           sh4der_kos_frame_id_t expected, pvr_ptr_t destination) {
    if(!sea || !frame || !sea->ready) return -EINVAL;
    if(sea->corners) {
        pvr_poly_hdr_t header;
        if(sh4der_kos_mirror_header(&header, history, expected, destination, false) < 0)
            return -errno;
        memcpy((uint8_t *)sea->pending.ordered.packets + sea->offset, &header, sizeof header);
        finish_mask(sea, history->image->uv);
    }
    *frame = sea->pending;
    sea->ready = false;
    return 0;
}
