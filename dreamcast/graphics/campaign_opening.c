#include "campaign_opening.h"
#include "campaign_cloud.h"

#include <errno.h>
#include <string.h>

extern int RhBase_GetScreenCenter(int *x, int *y);
extern int SzModel_IsModelDisp(int slot);
extern int SzModel_IsModelLoading(int slot);

typedef struct {
    dotr_campaign_opening_frame_t frame;
    const dotr_practice_model_draw_t *const *models;
    dotr_practice_model_work_t *work;
    dotr_practice_draw_view_t view;
    bool draw_models;
} opening_capture_t;

static bool spans_valid(const dotr_campaign_opening_frame_t *frame) {
    const dotr_field_packet_buffer_t *const spans[] = {&frame->opaque, &frame->cutout, &frame->ordered};
    for(unsigned i = 0; i < sizeof(spans) / sizeof(*spans); ++i) {
        const uintptr_t lo = (uintptr_t)spans[i]->packets;
        const size_t capacity = spans[i]->capacity;
        if(!lo || ((lo | spans[i]->bytes | capacity) & 31u) || capacity > UINTPTR_MAX - lo ||
           spans[i]->bytes > capacity)
            return false;
        for(unsigned j = 0; j < i; ++j) {
            const uintptr_t other = (uintptr_t)spans[j]->packets;
            if(lo < other + spans[j]->capacity && other < lo + capacity)
                return false;
        }
    }
    return true;
}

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
    dotr_practice_model_state_t state;
    int status = dotr_practice_model_capture(&state, model, &capture->view, capture->work);
    if(status < 0 || state.lighting.suppress_base_draw)
        return status;

    dotr_campaign_opening_frame_t *frame = &capture->frame;
    const size_t opaque_before = frame->opaque.bytes, cutout_before = frame->cutout.bytes;
    status = dotr_practice_opaque_append_split(&state, &capture->view, NULL, rotation, capture->work,
                                              16.0f, &frame->opaque, &frame->cutout);
    if(status < 0 || (opaque_before == frame->opaque.bytes && cutout_before == frame->cutout.bytes))
        return status;
    const dotr_practice_light_state_t *light = &state.lighting.light;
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
    dotr_practice_model_work_t *work, bool draw_models) {
    if(!frame || !models || !work || !spans_valid(frame))
        return -EINVAL;
    opening_capture_t capture = {
        .frame = *frame, .models = models, .work = work, .draw_models = draw_models,
    };
    int status = dotr_practice_draw_capture_view(&capture.view);
    if(status < 0)
        return status;
    /* Only authored overlay coordinates still need the packet origin. */
    int x, y;
    RhBase_GetScreenCenter(&x, &y);
    capture.frame.gs_origin_x = x - 0.5f * capture.view.view.width;
    capture.frame.gs_origin_y = y - 0.5f * capture.view.view.height;
    dotr_campaign_cloud_t cloud;
    status = dotr_campaign_capture_opening(draw_stone, &capture, &cloud);
    if(status < 0)
        return status;
    status = dotr_campaign_cloud_append(&cloud, &capture.frame.ordered);
    if(status < 0)
        return status;
    *frame = capture.frame;
    return 0;
}
