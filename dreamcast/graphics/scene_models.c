#include "scene_models.h"
#include "retained_surface.h"
#include "dreamcast/campaign_draw.h"
#include <errno.h>
#include <string.h>

extern int SzModel_IsModelDisp(int slot);
extern int SzModel_IsModelLoading(int slot);

typedef struct {
    const dotr_scene_models_t *models;
    dotr_scene_model_frame_t frame;
    dotr_practice_draw_view_t view;
    dotr_practice_model_state_t state;
    const dotr_practice_model_draw_t *cached;
} scene_capture_t;

int dotr_scene_append_prepared(dotr_scene_model_frame_t *frame, dotr_practice_model_state_t *state,
        const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
        const float *position, const int *rotation, float viewport_y) {
    const dotr_practice_model_draw_t *model = state->model;
    if(state->lighting.suppress_base_draw) return 0;
    size_t before=frame->opaque.bytes+frame->cutout.bytes+frame->ordered.bytes;
    int rc;
    if(state->homogeneous) {
        /* Both animated water grids straddle the camera. Keep X,Y,W for
         * the depth bed and both textured passes; dropping rejected
         * corners of a strip leaves the black bed visible at its edges. */
        rc=dotr_practice_model_project(state,view,position,rotation,work);
        if(rc<=0) return rc;
        /* Reflection textures have no display letterbox offset. */
        rc=dotr_surface_packets_at(&view->view,model,&work->project,frame,state->stone_surface,
                                   0,NULL,0,NULL,0.f,viewport_y,state->stone_surface);
    } else if(model->list==PVR_LIST_TR_POLY) {
        if(model->packed || model->animated_cells) return -ENOTSUP;
        /* Alpha projection takes position separately but uses the prepared
         * rotation. Never accumulate a ship turn into the next placement. */
        int saved[3];
        if(rotation) for(int i=0;i<3;++i) {
            saved[i]=state->placement.rotation[i];
            state->placement.rotation[i]=(int)((unsigned)saved[i]+(unsigned)rotation[i]);
        }
        rc=dotr_practice_alpha_append(state,view,position,work,viewport_y,
            frame->ordered.packets,frame->ordered.capacity,&frame->ordered.bytes);
        if(rotation) memcpy(state->placement.rotation,saved,sizeof(saved));
    } else if(model->list==PVR_LIST_OP_POLY && (model->blend_packets || model->sheet_phase)) {
        /* Sea captures the reflected actor before the main actor draw.
         * A fixed texture set needs no second pose tick or sheet selection. */
        if((model->packed && !model->fixed_actor_textures) || model->animated_cells)
            return -ENOTSUP;
        rc=dotr_practice_model_project(state,view,position,rotation,work);
        if(rc<=0) return rc;
        const dotr_field_mixed_t fixed={0};
        rc=dotr_retained_field_emit_mixed(&model->mesh,work->project.vertices,
            work->project.accepted,model->materials,viewport_y,model->sheet_phase ? model->sheet_phase : &fixed,
            &frame->opaque,&frame->cutout,&frame->ordered);
    } else if(model->list==PVR_LIST_OP_POLY) {
        rc=dotr_practice_opaque_append_split(state,view,position,rotation,work,
                                            viewport_y,&frame->opaque,&frame->cutout);
    } else return -ENOTSUP;
    if(rc || before==frame->opaque.bytes+frame->cutout.bytes+frame->ordered.bytes) return rc;
    const dotr_practice_light_state_t *light=&state->lighting.light;
    if(light->depth_fog || light->height_fog) {
        if(frame->has_fog && memcmp(frame->fog_rgba,light->fog_rgba,3)) return -ENOTSUP;
        memcpy(frame->fog_rgba,light->fog_rgba,sizeof(frame->fog_rgba));
        frame->has_fog=true;
    }
    return 0;
}

int dotr_scene_bind_surface(dotr_practice_model_state_t *state, const dotr_scene_surface_t *mesh) {
    if(!mesh->count || mesh->count != state->model->mesh.projected_count) return -ESTALE;
    state->homogeneous = true;
    state->stone_surface = true;
    state->stone_box = mesh->box;
    state->shade_back = mesh->shade_back;
    state->surface_groups = mesh->surface_groups;
    return 0;
}

static int emit(scene_capture_t *scene,unsigned slot,const float *position,
                const int *rotation,const float *scale,bool reuse,bool surface) {
    if(slot>=84) return -ERANGE;
    if(!SzModel_IsModelDisp(slot)) return 0;
    if(SzModel_IsModelLoading(slot)) return -EBUSY;
    const dotr_practice_model_draw_t *model=scene->models->slots[slot];
    if(!model || !model->asset) return -ENODATA;
    if(model->asset->slot!=slot) return -ESTALE;
    dotr_practice_model_work_t *work=scene->models->work;
    dotr_practice_model_state_t *state=&scene->state;
    if(!reuse || scene->cached!=model) {
        dotr_retained_draw_inputs_t input;
        if(!dotr_szmodel_capture_scaled_draw(slot,&input,&model->source,scale)) return -ENODATA;
        int rc=dotr_practice_model_prepare(state,model,&scene->view,work,&input);
        if(rc) return rc;
        scene->cached=reuse ? model : NULL;
    }
    state->homogeneous=surface;
    state->stone_surface=false;
    if(surface && scene->models->arena && slot>=7 && slot<20) {
        int rc = dotr_scene_bind_surface(state, &scene->models->arena[slot]);
        if(rc) return rc;
    }
    return dotr_scene_append_prepared(&scene->frame,state,&scene->view,work,position,rotation,16.0f);
}

static int stone_model(void *arg,unsigned slot,const int rotation[3]) {
    return emit(arg,slot,NULL,rotation,NULL,false,false);
}

static int map_model(void *arg,unsigned slot,const float *position,const int *rotation) {
    /* Consecutive markers borrow the same pose, material and lighting. */
    /* Only in the map set: slots 40/41 are also used by late Stonehenge. */
    return emit(arg,slot,position,rotation,NULL,true,slot==40 || slot==41);
}

static int battle_model(void *arg,const dotr_stage_draw_t *draw) {
    scene_capture_t *scene=arg;
    if(draw->kind!=DOTR_STAGE_MODEL || ((unsigned)draw->slot < 32 &&
       (scene->models->surface_slots & (1u << draw->slot)))) {
        if(draw->kind==DOTR_STAGE_MODEL) {
            if(!SzModel_IsModelDisp(draw->slot)) return 0;
            if(SzModel_IsModelLoading(draw->slot)) return -EBUSY;
        }
        scene->cached=NULL;
        if(!scene->models->special) return -ENOTSUP;
        if(draw->kind==DOTR_STAGE_MIRROR) {
            dotr_battle_mirror_t mirror;
            int rc=dotr_battle_capture_mirror(&mirror);
            if(rc<=0) return rc;
            dotr_stage_draw_t request=*draw;
            request.mirror=&mirror;
            return scene->models->special(scene->models->context,&request,&scene->view,&scene->frame);
        }
        return scene->models->special(scene->models->context,draw,&scene->view,&scene->frame);
    }
    /* Only the normal arena has a scale, constant for the entire batch.
     * Water subparts change motion frame even on consecutive calls. */
    const unsigned slot=draw->slot;
    bool surface=scene->models->arena && slot<20 && scene->models->arena[slot].count;
    return emit(scene,slot,draw->position,draw->rotation,draw->scale,draw->scale!=NULL,surface);
}

static int begin(scene_capture_t *scene,dotr_scene_model_frame_t *frame,
                 const dotr_scene_models_t *models) {
    if(!frame || !models || !models->work || !dotr_scene_spans_valid(frame)) return -EINVAL;
    scene->models=models;
    scene->frame=*frame;
    scene->cached=NULL;
    int rc=dotr_practice_draw_capture_view(&scene->view);
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    if(!rc) {
        extern int RhBase_GetScreenCenter(int *,int *);
        int x,y;
        RhBase_GetScreenCenter(&x,&y);
        scene->frame.gs_origin_x=x-.5f*scene->view.view.width;
        scene->frame.gs_origin_y=y-.5f*scene->view.view.height;
    }
#endif
    return rc;
}

int dotr_scene_capture_late_stones(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models) {
    scene_capture_t scene;
    int rc=begin(&scene,frame,models);
    if(!rc) rc=dotr_campaign_capture_stone(stone_model,&scene);
    if(!rc) *frame=scene.frame;
    return rc;
}

int dotr_scene_capture_map_view(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models,
                                dotr_practice_draw_view_t *view) {
    scene_capture_t scene;
    int rc=begin(&scene,frame,models);
    if(!rc) rc=dotr_campaign_capture_map(map_model,&scene);
    if(!rc && view) *view=scene.view;
    if(!rc) *frame=scene.frame;
    return rc;
}

int dotr_scene_capture_map(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models) {
    return dotr_scene_capture_map_view(frame,models,NULL);
}

int dotr_scene_capture_battle(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models) {
    scene_capture_t scene;
    int rc=begin(&scene,frame,models);
    if(!rc) rc=dotr_battle_capture_stage(battle_model,&scene);
    if(!rc) *frame=scene.frame;
    return rc;
}
