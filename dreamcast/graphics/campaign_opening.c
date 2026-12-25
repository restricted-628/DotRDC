#include "campaign_opening.h"
#include "campaign_cloud.h"
#include "retained_surface.h"
#include <sh4zam/shz_xmtrx.h>

#include <errno.h>
#include <string.h>

#ifdef DOTR_DATA_AFS
#include "campaign_stone_shades.inc"
_Static_assert(sizeof stone_shade_back / sizeof *stone_shade_back == DOTR_CAMPAIGN_STONE_COUNT,
               "one lighting plan per opening model");
#endif

extern int RhBase_GetScreenCenter(int *x, int *y);
extern int SzModel_IsModelDisp(int slot);
extern int SzModel_IsModelLoading(int slot);

typedef struct {
    dotr_campaign_opening_frame_t frame;
    const dotr_practice_model_draw_t *const *models;
    dotr_practice_model_work_t *work;
    dotr_practice_draw_view_t view;
    dotr_stone_cache_t *cache;
    unsigned previous, valid;
    bool draw_models;
#if SHZ_BACKEND == SHZ_SH4
    bool saved;
    shz_mat4x4_t entry;
#endif
} opening_capture_t;

static int draw_stone(void *context, unsigned slot, const int rotation[3]) {
    opening_capture_t *capture = context;
    if(!capture->draw_models || !SzModel_IsModelDisp(slot))
        return 0;
    if(SzModel_IsModelLoading(slot))
        return -EBUSY;
    const unsigned index = slot - DOTR_CAMPAIGN_STONE_FIRST;
    if(index >= DOTR_CAMPAIGN_STONE_COUNT || !capture->models[index])
        return -ENODATA;
    const dotr_practice_model_draw_t *model = capture->models[index];
    dotr_retained_draw_inputs_t input = {0};
    if(!model->asset || !dotr_szmodel_capture_retained_draw(model->asset->slot, &input, &model->source))
        return -ENODATA;
    if(input.lighting.suppress_base_draw)
        return 0;
    dotr_campaign_opening_frame_t *frame = &capture->frame;
    const size_t opaque_before = frame->opaque.bytes, cutout_before = frame->cutout.bytes;
    /* The grass and rotating sky cross the eye plane during the reveal.
     * Keep X,Y,W until the surface clipper has interpolated the edges. */
    if(model->animated_cells || model->blend_packets)
        return -ENOTSUP;
    const int zero[3] = {0};
    const int *angles = rotation ? rotation : zero;
    dotr_stone_span_t *span = &capture->cache->slots[index];
    const unsigned bit = 1u << index;
    /* Slots append in ascending order. At the identical offset no prior
     * writer can have touched these bytes since the snapshot was taken. */
    if((capture->previous & bit) && span->model == model && span->offset == opaque_before &&
       span->bytes <= frame->opaque.capacity - opaque_before &&
       !memcmp(&span->input, &input, sizeof(input)) &&
       !memcmp(span->rotation, angles, sizeof(span->rotation))) {
        frame->opaque.bytes += span->bytes;
        capture->valid |= bit;
    } else {
        dotr_practice_model_state_t state;
        int status = dotr_practice_model_prepare(&state, model, &capture->view, capture->work, &input);
        if(status < 0)
            return status;
        state.homogeneous = true;
        state.stone_surface = true;
#ifdef DOTR_DATA_AFS
        /* The game supplies a rotation override only for the mode-1 descent. */
        if(rotation) {
            state.shade_back = stone_shade_back[index];
            state.stone_box = stone_box[index];
        }
#endif
#if SHZ_BACKEND == SHZ_SH4
        /* Batch only cache misses. Each rigid mesh still loads its own
         * pose, so intervening clipping and animated draws can use XMTRX. */
        if(model->rigid_joint) {
            if(!capture->saved) {
                shz_xmtrx_store_4x4(&capture->entry);
                capture->saved = true;
            }
            state.scene_saves_xmtrx = true;
        }
#endif
        status = dotr_practice_model_project(&state, &capture->view, NULL, rotation, capture->work);
        if(status <= 0)
            return status;
        const size_t ordered_before = frame->ordered.bytes;
        status = dotr_surface_packets(&capture->view.view, model, &capture->work->project,
                                      frame, true, 0, NULL, 0, NULL);
        if(status < 0 || (opaque_before == frame->opaque.bytes && cutout_before == frame->cutout.bytes))
            return status;
        if(input.motion.kind == DOTR_MODEL_REST && !state.publish_coordinates &&
           cutout_before == frame->cutout.bytes && ordered_before == frame->ordered.bytes) {
            span->model = model;
            span->offset = opaque_before;
            span->bytes = frame->opaque.bytes - opaque_before;
            memcpy(&span->input, &input, sizeof(input));
            memcpy(span->rotation, angles, sizeof(span->rotation));
            capture->valid |= bit;
        }
    }
    const dotr_practice_light_state_t *light = &input.lighting.light;
    if(light->depth_fog || light->height_fog) {
        if(frame->has_fog && memcmp(frame->fog_rgba, light->fog_rgba, 3))
            return -ENOTSUP;
        memcpy(frame->fog_rgba, light->fog_rgba, sizeof(frame->fog_rgba));
        frame->has_fog = true;
    }
    return 0;
}

int dotr_campaign_opening_capture(dotr_campaign_opening_frame_t *frame,
    const dotr_practice_model_draw_t *const models[DOTR_CAMPAIGN_STONE_COUNT],
    dotr_practice_model_work_t *work, bool draw_models, dotr_stone_cache_t *cache) {
    if(!frame || !models || !work || !cache || !dotr_scene_spans_valid(frame))
        return -EINVAL;
    opening_capture_t capture = {
        .frame = *frame, .models = models, .work = work, .draw_models = draw_models, .cache = cache,
    };
    const unsigned previous = cache->valid;
    cache->valid = 0;
    int status = dotr_practice_draw_capture_view(&capture.view);
    if(status < 0)
        return status;
    /* Only authored overlay coordinates still need the packet origin. */
    if(previous && !memcmp(&cache->view, &capture.view, sizeof(cache->view)))
        capture.previous = previous;
    int x, y;
    RhBase_GetScreenCenter(&x, &y);
    capture.frame.gs_origin_x = x - 0.5f * capture.view.view.width;
    capture.frame.gs_origin_y = y - 0.5f * capture.view.view.height;
    dotr_campaign_cloud_t cloud;
    status = dotr_campaign_capture_opening(draw_stone, &capture, &cloud);
#if SHZ_BACKEND == SHZ_SH4
    if(capture.saved)
        shz_xmtrx_load_4x4(&capture.entry);
#endif
    if(status < 0)
        return status;
    status = dotr_campaign_cloud_append(&cloud, &capture.frame.ordered);
    if(status < 0)
        return status;
    *frame = capture.frame;
    memcpy(&cache->view, &capture.view, sizeof(cache->view));
    cache->valid = capture.valid;
    return 0;
}
