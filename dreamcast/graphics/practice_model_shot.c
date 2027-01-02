#include "practice_model_shot.h"

#include <errno.h>
#include <string.h>

/* Main-display strips may be trimmed, so emit the complete private
 * coverage from the original projection. Match the active camera and
 * all inputs affecting a directional draw under this same frame loan. */
static bool same_projection(const dotr_practice_shot_source_t *source,
                            const dotr_practice_draw_view_t *view,
                            const dotr_retained_draw_inputs_t *input) {
    const dotr_practice_model_work_t *w = source->work;
    const dotr_retained_draw_inputs_t *old = &w->shot.inputs;
    return w->shot.model == source->model &&
           !memcmp(&w->shot.view, view, sizeof(*view)) &&
           !memcmp(&old->placement, &input->placement, sizeof(input->placement)) &&
           !memcmp(&old->motion, &input->motion, sizeof(input->motion)) &&
           !memcmp(&old->lighting.light, &input->lighting.light, sizeof(input->lighting.light)) &&
           !memcmp(old->lighting.material_gain, input->lighting.material_gain,
                   sizeof(input->lighting.material_gain));
}

int dotr_practice_shot_record(void *context, const dotr_model_shot_key_t *key) {
    dotr_practice_shot_source_t *source = context;
    if(!source || !source->shot || !source->model || !source->model->asset ||
       !source->work || !key || !key->serial || source->coverage.bytes || source->color.bytes)
        return -EINVAL;
    if(source->shot->key.serial)
        return -EBUSY;
    if(source->model->asset->slot != key->slot)
        return -ESTALE;
    if(source->model->has_cutout || source->model->blend_packets || source->model->list != PVR_LIST_OP_POLY)
        return -ENOTSUP;

    /* Snapshot placement, lighting and motion now: the module can restore
     * its private camera immediately on return. Never tick the slot here. */
    dotr_practice_draw_view_t view;
    int status = dotr_practice_draw_capture_view(&view);
    if(status < 0)
        return status;
    if(view.view.width != 640 || view.view.height != 448)
        return -ENOTSUP;
    dotr_retained_draw_inputs_t inputs;
    if(!dotr_szmodel_capture_retained_shot(key->slot, &inputs, &source->model->source))
        return -ENODATA;
    dotr_field_packet_buffer_t coverage = source->coverage;
    if(same_projection(source, &view, &inputs)) {
        const retained_model_work_t *project = &source->work->project;
        status = dotr_retained_field_emit_split(&source->model->mesh, project->vertices,
            project->accepted, source->model->materials, 16.0f, &coverage, NULL);
    } else {
        dotr_practice_model_state_t state;
        status = dotr_practice_model_prepare(&state, source->model, &view, source->work, &inputs);
        if(status < 0)
            return status;
        status = dotr_practice_opaque_append_split(&state, &view, NULL, NULL,
                                                   source->work, 16.0f, &coverage, NULL);
    }
    if(status < 0)
        return status;
    status = dotr_practice_tint_prepare_snapshot(&source->shot->image, &coverage,
        inputs.lighting.light.fog_rgba, source->color.packets, source->color.capacity, source->compact);
    if(status < 0)
        return status;
    source->shot->key = *key;
    return 0;
}

int dotr_practice_shot_resolve(dotr_practice_model_shot_t *shot, const void *word,
    const void *bits, const pvr_render_ticket_t *preceding, const dotr_practice_tint_t **image) {
    if(!image)
        return -EINVAL;
    *image = NULL;
    if(!shot || !word || !bits)
        return -EINVAL;
    if(!shot->key.serial || memcmp(word, &shot->key, 8) ||
       memcmp(bits, (const uint8_t *)&shot->key + 8, 8))
        return -ESTALE;
    if(!shot->image.bytes)
        return 0;
    const int status = dotr_practice_tint_render(&shot->image, preceding);
    if(status < 0)
        return status;
    *image = &shot->image;
    return 1;
}

int dotr_practice_shot_retire(dotr_practice_model_shot_t *shot, bool close) {
    if(!shot)
        return -EINVAL;
    const int status = dotr_practice_tint_retire(&shot->image, close);
    if(!status)
        shot->key = (dotr_model_shot_key_t){0};
    return status;
}
