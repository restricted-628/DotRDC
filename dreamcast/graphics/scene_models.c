#include "scene_models.h"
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

static int emit(scene_capture_t *scene,unsigned slot,const float *position,
                const int *rotation,const float *scale,bool reuse) {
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
    if(state->lighting.suppress_base_draw) return 0;
    dotr_scene_model_frame_t *frame=&scene->frame;
    size_t before=frame->opaque.bytes+frame->cutout.bytes+frame->ordered.bytes;
    int rc;
    if(model->list==PVR_LIST_TR_POLY) {
        if(model->packed || model->animated_cells) return -ENOTSUP;
        /* Alpha projection takes position separately but uses the prepared
         * rotation. Never accumulate a ship turn into the next placement. */
        int saved[3];
        if(rotation) for(int i=0;i<3;++i) {
            saved[i]=state->placement.rotation[i];
            state->placement.rotation[i]=(int)((unsigned)saved[i]+(unsigned)rotation[i]);
        }
        rc=dotr_practice_alpha_append(state,&scene->view,position,work,16.0f,
            frame->ordered.packets,frame->ordered.capacity,&frame->ordered.bytes);
        if(rotation) memcpy(state->placement.rotation,saved,sizeof(saved));
    } else if(model->list==PVR_LIST_OP_POLY && model->has_blend) {
        if(model->packed || model->animated_cells) return -ENOTSUP;
        rc=dotr_practice_model_project(state,&scene->view,position,rotation,work);
        if(rc<=0) return rc;
        const dotr_field_mixed_t fixed={0};
        rc=dotr_retained_field_emit_mixed(&model->mesh,work->project.vertices,
            work->project.accepted,model->materials,16.0f,&fixed,
            &frame->opaque,&frame->cutout,&frame->ordered);
    } else if(model->list==PVR_LIST_OP_POLY) {
        rc=dotr_practice_opaque_append_split(state,&scene->view,position,rotation,work,
                                            16.0f,&frame->opaque,&frame->cutout);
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

static int map_model(void *arg,unsigned slot,const float *position,const int *rotation) {
    /* Consecutive markers borrow the same pose, material and lighting. */
    return emit(arg,slot,position,rotation,NULL,true);
}

static int battle_model(void *arg,const dotr_stage_draw_t *draw) {
    scene_capture_t *scene=arg;
    if(draw->kind!=DOTR_STAGE_MODEL) {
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
    return emit(scene,draw->slot,draw->position,draw->rotation,draw->scale,draw->scale!=NULL);
}

static int begin(scene_capture_t *scene,dotr_scene_model_frame_t *frame,
                 const dotr_scene_models_t *models) {
    if(!frame || !models || !models->work || !dotr_scene_spans_valid(frame)) return -EINVAL;
    scene->models=models;
    scene->frame=*frame;
    scene->cached=NULL;
    return dotr_practice_draw_capture_view(&scene->view);
}

int dotr_scene_capture_map(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models) {
    scene_capture_t scene;
    int rc=begin(&scene,frame,models);
    if(!rc) rc=dotr_campaign_capture_map(map_model,&scene);
    if(!rc) *frame=scene.frame;
    return rc;
}

int dotr_scene_capture_battle(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models) {
    scene_capture_t scene;
    int rc=begin(&scene,frame,models);
    if(!rc) rc=dotr_battle_capture_stage(battle_model,&scene);
    if(!rc) *frame=scene.frame;
    return rc;
}
