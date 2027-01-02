#include "battle_sea.h"
#include "retained_surface.h"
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
    rc=dotr_scene_bind_surface(&state,&ctx->models->arena[draw->slot]);
    if(rc) return rc;
    /* The reflection lookup uses screen coordinates on the clipped
     * water boundary. Share rigid lighting there, but classify and clip
     * all six planes normally. Only ordinary scenery can overhang. */
    if(mask) state.stone_surface=false;
    rc=dotr_practice_model_project(&state,view,NULL,NULL,work);
    if(rc<=0) return rc;
    size_t before=frame->opaque.bytes+frame->cutout.bytes+frame->ordered.bytes;
    if(mask && !sea->layers) return -EINVAL;
    size_t offset=frame->ordered.bytes, corners=0;
    rc=dotr_surface_packets_at(&view->view,model,&work->project,frame,!mask,mask?sea->layers:0,
                               mask && sea->layers==1 ? distort : NULL,ctx->seconds,&corners,
                               0.f,16.f,!mask);
    if(!rc && corners) {
        sea->offset=offset;
        sea->corners=corners;
    }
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
                          dotr_sea_style_t style, float seconds,
                          const dotr_scene_surface_t **surfaces) {
    extern int battleLoadedStage;
    if(!sea || !frame || !work || !surfaces || (style != DOTR_SEA_FIVE_LAYERS && style != DOTR_SEA_WAVES)) return -EINVAL;
    if(sea->ready) return -EBUSY;
    if(battleLoadedStage != 4) return -ESTALE;
    dotr_scene_models_t models;
    int rc = dotr_battle_fields_scene(owner, lease, &models);
    if(rc) return rc;
    if(!models.arena || !models.slots[15] || !models.slots[15]->asset || models.slots[15]->asset->slot != 15)
        return -ESTALE;
    *sea = (dotr_battle_sea_t){.pending=*frame, .layers=style == DOTR_SEA_WAVES ? 1 : 5};
    sea_context_t ctx = {sea, &models, seconds};
    models.work = work;
    models.special = water;
    models.surface_slots = (1u<<8) | (1u<<10) | (1u<<15);
    models.context = &ctx;
    rc = dotr_scene_capture_battle(&sea->pending, &models);
    if(rc) return rc;
    *surfaces = models.arena;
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
