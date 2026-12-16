/* Exercise the actual slot visitor with controlled projection output. */
#include "campaign_opening.h"
#include "campaign_cloud.h"
#include <errno.h>
#include <string.h>

static unsigned projections, inputs, clouds, hidden;
static int camera, turn, light, motion, fail;
static _Alignas(32) unsigned char packets[256];
static dotr_stone_cache_t cache;
static dotr_practice_model_work_t work;
volatile unsigned checks, errors;
#define CHECK(c) do { ++checks; if(!(c)) ++errors; } while(0)

static int emit(dotr_scene_model_frame_t *frame) {
    if(fail) return -ENOSPC;
    memset((uint8_t *)frame->opaque.packets+frame->opaque.bytes, projections, 32);
    frame->opaque.bytes += 32;
    return 0;
}
#define DOTR_RETAINED_SURFACE_H
#define dotr_surface_packets(v,m,p,f,...) emit(f)
#include "../graphics/campaign_opening.c"

int RhBase_GetScreenCenter(int *x,int *y) { *x=320; *y=224; return 0; }
int SzModel_IsModelDisp(int slot) { return (unsigned)slot != hidden; }
int SzModel_IsModelLoading(int slot) { (void)slot; return 0; }
int dotr_practice_draw_capture_view(dotr_practice_draw_view_t *view) {
    view->view.width = 640;
    view->view.height = 448;
    view->world_to_view[0] = camera;
    return 0;
}
int dotr_campaign_capture_opening(dotr_campaign_stone_draw_t draw, void *ctx,
                                  dotr_campaign_cloud_t *cloud) {
    int rotation[3] = {0,turn,0};
    *cloud = (dotr_campaign_cloud_t){0};
    int rc = draw(ctx,34,NULL);
    return rc ? rc : draw(ctx,35,rotation);
}
int dotr_campaign_cloud_append(const dotr_campaign_cloud_t *cloud, dotr_field_packet_buffer_t *field) {
    (void)cloud; (void)field; ++clouds;
    return 0;
}
int dotr_szmodel_capture_retained_draw(int slot, dotr_retained_draw_inputs_t *input,
                                      const dotr_retained_draw_source_t *source) {
    (void)source; ++inputs;
    input->lighting.light.depth_fog = true;
    input->lighting.light.fog_rgba[0] = light;
    input->motion.kind = slot==35 && motion ? DOTR_MODEL_FLOAT : DOTR_MODEL_REST;
    return 1;
}
int dotr_practice_model_prepare(dotr_practice_model_state_t *state,
    const dotr_practice_model_draw_t *model, const dotr_practice_draw_view_t *view,
    dotr_practice_model_work_t *scratch, const dotr_retained_draw_inputs_t *input) {
    (void)model; (void)view; (void)scratch;
    *state = (dotr_practice_model_state_t){.lighting=input->lighting};
    return 0;
}
int dotr_practice_model_project(const dotr_practice_model_state_t *state,
    const dotr_practice_draw_view_t *view, const float position[3], const int rotation[3],
    dotr_practice_model_work_t *scratch) {
    (void)view; (void)position; (void)rotation; (void)scratch;
    CHECK(state->homogeneous);
    ++projections;
    return 1;
}
static void step(bool visible, unsigned expected) {
    static const dotr_practice_model_asset_t asset[] = {{.slot=34},{.slot=35}};
    static const dotr_practice_model_draw_t models[] = {{.asset=asset},{.asset=asset+1}};
    const dotr_practice_model_draw_t *slots[8] = {models,models+1};
    dotr_campaign_opening_frame_t frame = {
        .opaque={packets,128,0}, .cutout={packets+128,32,0}, .ordered={packets+160,96,0}
    };
    unsigned before = projections, reads = inputs, ticks = clouds;
    int rc = dotr_campaign_opening_capture(&frame,slots,&work,visible,&cache);
    CHECK(projections == before+expected);
    if(fail) {
        CHECK(rc == -ENOSPC && !cache.valid && !frame.opaque.bytes);
        return;
    }
    CHECK(!rc && clouds == ticks+1);
    CHECK(inputs == reads+(visible ? (hidden ? 1 : 2) : 0));
    CHECK(frame.opaque.bytes == (visible ? (hidden ? 32 : 64) : 0));
    CHECK(!visible || (frame.has_fog && frame.fog_rgba[0] == light));
}
__attribute__((noinline)) void cache_done(void) { __asm__ volatile(""); }
int main(void) {
    step(true,2);
    step(true,0);
    CHECK(packets[0] == 1 && packets[32] == 2);
    ++turn; step(true,1);
    CHECK(packets[0] == 1 && packets[32] == 3);
    ++camera; step(true,2);
    ++light; step(true,2);
    motion=1; step(true,1); step(true,1);
    motion=0; step(true,1);
    hidden=34; step(true,1);
    hidden=0; step(true,2);
    step(false,0); step(true,2);
    fail=1; ++camera; step(true,1);
    fail=0; step(true,2);
    cache_done();
    return errors != 0;
}
