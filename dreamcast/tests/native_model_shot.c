/* Real effect entry, slot inputs, crop, submission and ticket checks.
 * Supply one controlled mesh projection and a delayed PVR endpoint. */
#include "battle_flare_pvr.h"
#include "practice_actor_frame.h"
#include <errno.h>
#include <string.h>
#include "practice_world_frame.h"
#include "battle_world.h"
#include "../graphics/practice_world_flare.inc"

extern int SzEffect_ModelShotTexture2(int, int, int, int);
extern int SzEffect_ModelShotTextureWithFunc2(int, int, int, int, int, int);
extern void SzEffect_ModelShotTextureWithFunc(int, int, int, int, int);
void *modelSlots[84];
_Alignas(16) float D_00292FD0[4], D_00292FE0[4];
static _Alignas(16) uint8_t slot[0x220];
static _Alignas(32) pvr_vertex_t coverage[4], color[4];
static _Alignas(32) uint8_t pixels[512];
static volatile unsigned checks, failures, failed_line;
static unsigned submitted, released, clipped, completed, bad_ticket, actor_pass;
#define CHECK(c) do { ++checks; if(!(c)) { if(!failures) failed_line=__LINE__; ++failures; } } while(0)

int SzDuel_GetUnitModelID(int side, int unit) {
    return (side == 2 && unit == 10) || (!side && !unit) ? 30 : -1;
}

int dotr_szview_capture_practice_light(dotr_practice_light_state_t *out, int set,
                                       float gain, int fog) {
    CHECK(set == 5 && !fog);
    *out = (dotr_practice_light_state_t){0};
    return 1;
}

int dotr_practice_draw_capture_view(dotr_practice_draw_view_t *view) {
    *view = (dotr_practice_draw_view_t){0};
    view->view.width = 640;
    view->view.height = 448;
    return 0;
}

int dotr_practice_model_prepare(dotr_practice_model_state_t *state,
        const dotr_practice_model_draw_t *model, const dotr_practice_draw_view_t *view,
        dotr_practice_model_work_t *work, const dotr_retained_draw_inputs_t *inputs) {
    CHECK(!inputs->lighting.suppress_base_draw && !inputs->lighting.has_previous_center);
    CHECK(slot[0x20c] == 0x62 && inputs->placement.recenter);
    *state = (dotr_practice_model_state_t){.model = model, .lighting = inputs->lighting};
    return 0;
}

int dotr_practice_opaque_append_split(const dotr_practice_model_state_t *state,
        const dotr_practice_draw_view_t *view, const float position[3], const int rotation[3],
        dotr_practice_model_work_t *work, float dy, dotr_field_packet_buffer_t *opaque,
        dotr_field_packet_buffer_t *cutout) {
    CHECK(!position && !rotation && !cutout && dy == 16 && opaque->packets == coverage);
    if(clipped) return 0;
    for(unsigned i = 1; i <= 3; ++i)
        coverage[i] = (pvr_vertex_t){ .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = i == 2 ? 111 : 100, .y = i == 3 ? 75 : 66, .z = 0.5f };
    opaque->bytes = sizeof(coverage);
    return 0;
}

int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h,
        pvr_txr_surface_format_t fmt, pvr_txr_surface_layout_t layout, bool mips) {
    CHECK(w == (actor_pass == 4 ? 256 : 16) && h == w && fmt == PVR_TXR_SURFACE_RGB565 &&
          layout == PVR_TXR_SURFACE_LINEAR && !mips);
    *s = (pvr_txr_surface_t){ .vram = pixels, .width = w, .height = h };
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    released += s->vram != NULL;
    *s = (pvr_txr_surface_t){0};
}
int pvr_txr_surface_begin_render(const pvr_txr_surface_t *s, uint32_t w, uint32_t h) {
    CHECK(s->vram == pixels && (actor_pass==4 ? w==160 && h==224 : w==12 && h==10));
    return 0;
}
int pvr_render_ticket_wait(const pvr_render_ticket_t *t, pvr_render_stage_t stage, unsigned ms) {
    CHECK(t->id == 77 && stage == PVR_RENDER_STAGE_COMPLETE && ms);
    return 0;
}
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t, pvr_render_stage_t *stage) {
    CHECK(t->id == 88);
    *stage = completed ? PVR_RENDER_STAGE_COMPLETE : PVR_RENDER_STAGE_RENDERING;
    return 0;
}
int pvr_wait_ready(void) { return 0; }
static unsigned matte_pass, post_pass;
static _Alignas(32) uint8_t post_packets[160];
int pvr_list_begin(pvr_list_t list) {
    CHECK(list == PVR_LIST_OP_POLY || (post_pass && !matte_pass && list == PVR_LIST_TR_POLY));
    return 0;
}
int pvr_list_finish(void) { return 0; }
int dotr_pvr_enter_ordered_pass(void) { return 0; }
void pvr_poly_cxt_col(pvr_poly_cxt_t *c, pvr_list_t list) {
    CHECK(matte_pass ? list == PVR_LIST_OP_POLY :
          actor_pass == 3 && list == PVR_LIST_TR_POLY);
    memset(c, 0, sizeof(*c));
}
static unsigned backgrounds;
int pvr_scene_set_background_plane(const pvr_background_plane_t *bg) {
    CHECK(bg->depth > 0 && !bg->vertices[0].color && !bg->vertices[1].color &&
          !bg->vertices[2].color && bg->vertices[1].x == 24 && bg->vertices[2].y == 20);
    ++backgrounds;
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    CHECK(s->vram == pixels);
    return PVR_TXRFMT_RGB565;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c, pvr_list_t list, int fmt, int w, int h,
                      pvr_ptr_t tex, pvr_filter_mode_t filter) {
    CHECK(list == PVR_LIST_TR_POLY && fmt == PVR_TXRFMT_RGB565 && w == (actor_pass==4 ? 256 : 16) && h == w &&
          tex == pixels && filter == PVR_FILTER_NONE);
    memset(c, 0, sizeof(*c));
}
static int alpha_fan;
void pvr_poly_compile(pvr_poly_hdr_t *h, const pvr_poly_cxt_t *c) {
    if(matte_pass)
        CHECK(c->gen.fog_type==PVR_FOG_DISABLE);
    else if(actor_pass == 3)
        CHECK(c->depth.write == PVR_DEPTHWRITE_DISABLE && c->depth.comparison == PVR_DEPTHCMP_EQUAL &&
              c->blend.src == PVR_BLEND_ONE && c->blend.dst == PVR_BLEND_ONE &&
              c->gen.fog_type == PVR_FOG_DISABLE);
    else if(actor_pass == 2)
        CHECK(c->depth.write == PVR_DEPTHWRITE_ENABLE && c->depth.comparison == PVR_DEPTHCMP_GREATER &&
              c->blend.src == PVR_BLEND_SRCALPHA && c->blend.dst == PVR_BLEND_INVSRCALPHA &&
              c->txr.env == PVR_TXRENV_MODULATEALPHA);
    else if(actor_pass)
        CHECK(c->depth.write == PVR_DEPTHWRITE_ENABLE && c->blend.src == PVR_BLEND_ONE &&
              c->blend.dst == PVR_BLEND_ZERO && c->txr.env == PVR_TXRENV_REPLACE);
    else
        CHECK(c->depth.write == PVR_DEPTHWRITE_DISABLE && c->blend.src == PVR_BLEND_SRCALPHA &&
              c->blend.dst == (alpha_fan ? PVR_BLEND_INVSRCALPHA : PVR_BLEND_ONE) && c->txr.env == PVR_TXRENV_MODULATEALPHA);
    memset(h, 0, sizeof(*h));
}
void pvr_fog_vertex_color(float r, float g, float b) { CHECK(!r && !g && !b); }
int pvr_prim(const void *data, size_t bytes) {
    if(data==post_packets) {
        CHECK(post_pass && !matte_pass && bytes==sizeof post_packets);
        ++post_pass;
        return 0;
    }
    if(matte_pass)
        CHECK(color[1].argb==0xffffffffu && !color[1].oargb && !coverage[1].argb);
    ++submitted;
    CHECK(data == color && bytes == sizeof(coverage));
    if(actor_pass==4) {
        CHECK(color[1].x==0 && color[1].y==0 && color[2].x==159.5f && color[3].y==223);
        return 0;
    }
    CHECK(color[1].x == 0 && color[1].y == 0 && color[2].x == 11 && color[3].y == 9);
    CHECK(coverage[1].x == 100 && coverage[1].y == 66);
    return 0;
}
int pvr_scene_finish_tracked(pvr_render_ticket_t *t) {
    *t = (pvr_render_ticket_t){.id=88, .width=12, .height=10, .stride=16,
                               .target=pixels, .to_texture=!bad_ticket};
    if(actor_pass==4) { t->width=160; t->height=224; t->stride=256; }
    return 0;
}

int ShFx_isTimer(uint8_t *e) { --*e; return 1; }
void ShFx_AdjustPoint(void *e, void *p) {}
void RhView_GetWorldScreenMatrix(void *m) {}
void *SzView_GetSP(int view) { static float eye[4]; return eye; }
void ShFx_Vec2Mat(const void *d, void *r) {}
void RhGeom_MulMatrixVector(void *out, void *r, void *v) { memcpy(out, v, 16); }
int Ex3d_RotTransPers(void *point, void *m, void *out, float *w) {
    uint32_t xyz[] = { (27648 + 106*16) | ((29184u + 55*16) << 16), 0x800000 };
    memcpy(out, xyz, sizeof(xyz));
    return 1;
}
int ShFx_isClipSC(void *p) { return 1; }

int dotr_battle_pool_flare_tail(dotr_field_packet_buffer_t *tail) {
    CHECK(tail && !tail->bytes && tail->capacity==320);
    return 0;
}
static void flare(dotr_practice_shot_source_t *src) {
    static _Alignas(32) pvr_vertex_t packets[128], replay[128];
    uint8_t emitter[56] = {10,0,10,0,0,0,0,0,18,2,255,10,10,2,0,0,
                           0,64,128,64,0,64,128,16};
    dotr_field_packet_buffer_t out = {packets, sizeof(packets)};
    dotr_flare_capture_t frame;
    dotr_flare_fan_t fan;
    completed = 0;
    CHECK(!dotr_practice_flare_begin(&frame, &fan, 1, src));
    CHECK(dotr_battle_flare_draw(emitter, 1) == 1 && emitter[0] == 9);
    CHECK(dotr_practice_flare_append(&frame, src->shot, NULL, &out) == -EBUSY);
    CHECK(!dotr_flare_finish(&frame, 1) && frame.count == 1);
    dotr_field_packet_buffer_t deferred={replay,sizeof(replay)};
    CHECK(!dotr_practice_flare_record(&frame,src->shot,&deferred) && deferred.bytes);
    CHECK(emitter[0]==9);
    CHECK(dotr_practice_flare_append(&frame, src->shot, NULL, &out) == -EAGAIN && !out.bytes);
    CHECK(dotr_practice_shot_retire(src->shot, true) == -EAGAIN);
    completed = 1;
    out.capacity = 256;
    CHECK(dotr_practice_flare_append(&frame, src->shot, NULL, &out) == -ENOSPC && !out.bytes);
    out.capacity = sizeof(packets);
    CHECK(!dotr_practice_flare_append(&frame, src->shot, NULL, &out));
    CHECK(deferred.bytes==out.bytes && !memcmp(packets,replay,out.bytes));
    unsigned strips = 0;
    for(unsigned i = 1; i < out.bytes/32; ++i) {
        const pvr_vertex_t v = packets[i];
        CHECK(v.u >= -0.00001f && v.u <= 0.75001f && v.v >= -0.00001f && v.v <= 0.62501f);
        CHECK(v.z == 0.5f && (v.argb & 0xffffff) == 0xff8000);
        if(strips < 8) {
            const float dx = v.x - 100 - 16*v.u, dy = v.y - 66 - 16*v.v;
            CHECK(dx > -0.001f && dx < 0.001f && dy > -0.001f && dy < 0.001f);
        }
        strips += v.flags == PVR_CMD_VERTEX_EOL;
    }
    CHECK(strips == 16);
    dotr_field_packet_buffer_t again = {replay, sizeof(replay)};
    CHECK(!dotr_practice_flare_append(&frame, src->shot, NULL, &again));
    CHECK(again.bytes == out.bytes && !memcmp(packets, replay, out.bytes) && emitter[0] == 9);
    CHECK(submitted == 2 && backgrounds == 2);
    /* At the viewport origin the top-left spoke has zero area. */
    dotr_flare_fan_t saved=fan;
    fan.x=fan.y=0;
    fan.rings=fan.mask=1;
    deferred.bytes=0;
    CHECK(!dotr_practice_flare_record(&frame,src->shot,&deferred) && !deferred.bytes);
    fan=saved;
    fan.center[0]=fan.center[1]=fan.center[2]=144;
    fan.center[3]=64;
    deferred.bytes=0;
    CHECK(!dotr_practice_flare_record(&frame,src->shot,&deferred) && deferred.bytes);
    unsigned before=deferred.bytes;
    fan.center[3]=128;
    CHECK(dotr_practice_flare_record(&frame,src->shot,&deferred)==-ENOTSUP && deferred.bytes==before);
    fan.center[3]=64;
    fan.blend = 1;
    CHECK(dotr_practice_flare_append(&frame, src->shot, NULL, &again) == -ENOTSUP);
    alpha_fan=1;
    fan.center[0]=fan.center[1]=fan.center[2]=128;
    deferred.bytes=0;
    CHECK(!dotr_practice_flare_record(&frame,src->shot,&deferred) && deferred.bytes);
    alpha_fan=0;
    fan.blend = 2;
    CHECK(!dotr_practice_shot_retire(src->shot, false));
    CHECK(dotr_practice_flare_append(&frame, src->shot, NULL, &again) == -ESTALE);
}

static void tile_depth(void) {
    _Alignas(32) pvr_vertex_t tile[4], result[5];
    memcpy(tile, coverage, sizeof(tile));
    pvr_poly_hdr_t original = {0};
    original.m1.culling = PVR_CULLING_CW;
    memcpy(tile, &original, sizeof(original));
    tile[1].z = 0.01f;
    tile[2].z = 0.02f;
    tile[3].z = 0.04f;
    tile[2].oargb = 0xffffffff;
    tile[2].u = 0.25f;
    tile[2].v = 0.75f;
    const dotr_practice_selected_tile_t selected = {
        .source = {.active = 1, .rgba = {255,128,64,192}},
        .model_packets = tile, .model_bytes = sizeof(tile)
    };
    dotr_field_packet_buffer_t dst = {result, sizeof(result)-32, 32};
    const unsigned before = submitted;
    actor_pass = 3;
    result[0].argb = 0x12345678;
    CHECK(dotr_practice_tile_tint_append(&selected,&dst) == -ENOSPC && dst.bytes == 32);
    dst.capacity = sizeof(result);
    CHECK(!dotr_practice_tile_tint_append(&selected,&dst) && dst.bytes == sizeof(result));
    CHECK(submitted == before && result[0].argb == 0x12345678);
    pvr_poly_hdr_t h;
    memcpy(&h, result+1, sizeof(h));
    CHECK(h.m1.culling == original.m1.culling);
    for(unsigned i=1; i<4; ++i) {
        CHECK(result[i+1].flags == tile[i].flags && result[i+1].x == tile[i].x &&
              result[i+1].y == tile[i].y && result[i+1].z == tile[i].z);
        CHECK(result[i+1].argb == 0xffffc060 && !result[i+1].oargb);
        CHECK(result[i+1].u == tile[i].u && result[i+1].v == tile[i].v);
    }
    CHECK(tile[2].oargb == 0xffffffff);
    dst = (dotr_field_packet_buffer_t){tile, sizeof(tile), 0};
    CHECK(dotr_practice_tile_tint_append(&selected,&dst) == -EINVAL && !dst.bytes);
    actor_pass = 0;
}

extern int leader_fade_filters(dotr_duel_unit_filter_t out[16]);
static void actor_retry(void) {
    /* A zero post-gain alpha still takes the filtered path. Reuse the
     * reserved output only after the offscreen render completes. */
    dotr_practice_actor_layer_t layer = {
        .coverage={coverage,sizeof coverage,sizeof coverage}, .depth=0xfffff6,
        .filter={.overlay_mode=1,.overlay_raw_alpha=1,.composite_rgba={128,128,128,128}},
    };
    dotr_field_packet_buffer_t dst={color,sizeof color,0};
    dotr_practice_tint_t tint={0};
    actor_pass=1;
    completed=0;
    const unsigned before=submitted;
    CHECK(dotr_practice_tint_prepare_actor(&tint,&layer,color,sizeof color)==1);
    CHECK(dotr_practice_tint_render(&tint,NULL)==-EAGAIN);
    CHECK(dotr_practice_tint_render(&tint,NULL)==-EAGAIN && submitted==before+1);
    CHECK(dotr_practice_tint_append(&tint,&dst)==-EAGAIN && !dst.bytes && !color[1].x);
    completed=1;
    CHECK(!dotr_practice_tint_render(&tint,NULL) && submitted==before+1);
    CHECK(!dotr_practice_tint_append(&tint,&dst) && dst.bytes==sizeof color);
    CHECK(color[1].x==100 && color[1].y==66 && color[2].u==11/16.f && color[3].v==9/16.f);
    CHECK(!dotr_practice_tint_retire(&tint,true));
#ifdef DOTR_BOARD_VQ
    actor_pass=4;
    pvr_vertex_t saved[4];
    memcpy(saved,coverage,sizeof saved);
    coverage[1].x=coverage[3].x=0;
    coverage[1].y=coverage[2].y=16;
    coverage[2].x=638;
    coverage[3].y=462;
    dst.bytes=0;
    CHECK(dotr_practice_tint_prepare_actor(&tint,&layer,color,sizeof color)==1);
    CHECK(!dotr_practice_tint_render(&tint,NULL));
    CHECK(!dotr_practice_tint_append(&tint,&dst));
    CHECK(color[2].x==638 && color[3].y==462 && color[2].u==159.5f/256 && color[3].v==223.f/256);
    CHECK(!dotr_practice_tint_retire(&tint,true));
    memcpy(coverage,saved,sizeof saved);
#endif
    actor_pass=2;
    CHECK(dotr_campaign_tint_prepare_leader(&tint,&layer,color,sizeof color)==-ENOTSUP);
    layer.filter.overlay_mode=0;
    layer.filter.composite_rgba[3]=0;
    CHECK(!dotr_campaign_tint_prepare_leader(&tint,&layer,NULL,0) && !tint.target.vram);
    /* Board entry leaves filter mode 1 set with no active highlight. Both
     * leaders can be on the same eight-point visibility ramp. */
    layer.filter.overlay_mode=1;
    layer.filter.overlay_raw_alpha=0;
    CHECK(!dotr_practice_tint_prepare_actor(&tint,&layer,NULL,0) && !tint.target.vram);
    dotr_duel_unit_filter_t filters[16]={0};
    CHECK(leader_fade_filters(filters));
    for(unsigned alpha=8;alpha<128;alpha+=8) {
        layer.filter=filters[alpha/8-1];
        dst.bytes=0;
        completed=0;
        CHECK(dotr_practice_tint_prepare_actor(&tint,&layer,color,sizeof color)==1);
        CHECK(!tint.additive_rgb && dotr_practice_tint_render(&tint,NULL)==-EAGAIN);
        CHECK(dotr_practice_tint_append(&tint,&dst)==-EAGAIN && !dst.bytes);
        completed=1;
        CHECK(!dotr_practice_tint_render(&tint,NULL));
        CHECK(!dotr_practice_tint_append(&tint,&dst) && dst.bytes==sizeof color);
        CHECK((color[1].argb>>24)==((alpha*255+64)>>7) && color[1].z==color[3].z);
        CHECK(!dotr_practice_tint_retire(&tint,alpha==120) && !tint.fade_alpha);
    }
    layer.filter.overlay_mode=0;
    for(unsigned alpha=4;alpha<128;alpha+=4) {
        layer.filter.composite_rgba[3]=alpha;
        dst.bytes=0;
        completed=0;
        CHECK(dotr_campaign_tint_prepare_leader(&tint,&layer,color,sizeof color)==1);
        CHECK(dotr_practice_tint_render(&tint,NULL)==-EAGAIN);
        CHECK(dotr_practice_tint_retire(&tint,false)==-EAGAIN);
        completed=1;
        CHECK(!dotr_practice_tint_render(&tint,NULL));
        CHECK(!dotr_practice_tint_append(&tint,&dst) && dst.bytes==sizeof color);
        CHECK((color[1].argb>>24)==((alpha*255+64)>>7) && color[1].argb==color[3].argb &&
              color[1].z==color[3].z && color[1].z>0);
        CHECK(!dotr_practice_tint_retire(&tint,alpha==124) && !tint.fade_alpha);
    }
    actor_pass=0;
}

__attribute__((noinline)) int shot_result(void) { return failures != 0; }
int main(void) {
    static dotr_practice_model_work_t work;
    static dotr_practice_model_shot_t shot;
    dotr_practice_model_asset_t asset = {.slot=30};
    dotr_practice_model_draw_t model = {.asset=&asset, .list=PVR_LIST_OP_POLY};
    dotr_practice_shot_source_t src = {&shot, &model, &work,
        {coverage, sizeof(coverage)}, {color, sizeof(color)}};
    dotr_model_shot_sink_t sink = {&src, dotr_practice_shot_record};
    const dotr_practice_tint_t *img;
    const pvr_render_ticket_t last = {.id=77};
    uint8_t ids[22] = {0}, stale[22];
    const int a = (int)(ids+1), b = (int)(ids+12);
    modelSlots[30] = slot;
    slot[0x1f3] = 5;
    slot[0x1fe] = 1;
    slot[0x20c] = 0x62;
    CHECK(!SzEffect_ModelShotTexture2(0, 0, a, b));
    CHECK(!dotr_model_shots_begin(&sink));
    CHECK(dotr_model_shots_begin(&sink) == -EBUSY);
    CHECK(!SzEffect_ModelShotTexture2(-1, 0, a, b));
    CHECK(!SzEffect_ModelShotTexture2(0x20b, 0, a, b));
    CHECK(!SzEffect_ModelShotTexture2(0x101, 0, a, b));
    CHECK(SzEffect_ModelShotTexture2(0x20a, 1, a, b));
    CHECK(!dotr_model_shots_end(&sink));
    CHECK(!ids[0] && !ids[9] && !ids[11] && !ids[20] && shot.key.filter == 1);
    memcpy(stale, ids, sizeof(ids));
    CHECK(dotr_practice_shot_resolve(&shot, ids+1, ids+12, &last, &img) == -EAGAIN && !img);
    CHECK(dotr_practice_shot_retire(&shot, true) == -EAGAIN && !released);
    completed = 1;
    CHECK(dotr_practice_shot_resolve(&shot, ids+1, ids+12, NULL, &img) == 1);
    CHECK(img && img->x == 100 && img->y == 66 && !img->additive_rgb);
    CHECK(dotr_practice_shot_resolve(&shot, ids+1, ids+12, NULL, &img) == 1 && submitted == 1);
    CHECK(!dotr_practice_shot_retire(&shot, false) && !released);
    flare(&src);
    CHECK(!dotr_model_shots_begin(&sink));
    SzEffect_ModelShotTextureWithFunc(1, a, b, 0, 123);
    CHECK(dotr_model_shots_end(&sink) == -ENOTSUP && !memcmp(stale, ids, sizeof(ids)));
    CHECK(!dotr_model_shots_begin(&sink));
    slot[0x20c] |= 8;
    CHECK(!SzEffect_ModelShotTexture2(0, 0, a, b));
    CHECK(dotr_model_shots_end(&sink) == -ENODATA);
    slot[0x20c] &= ~8;
    CHECK(!dotr_model_shots_begin(&sink));
    clipped = 1;
    CHECK(SzEffect_ModelShotTextureWithFunc2(0, 0, a, b, 0, 0));
    CHECK(!dotr_model_shots_end(&sink));
    CHECK(dotr_practice_shot_resolve(&shot, stale+1, stale+12, NULL, &img) == -ESTALE && !img);
    CHECK(!dotr_practice_shot_resolve(&shot, ids+1, ids+12, NULL, &img) && !img);
    CHECK(!dotr_practice_shot_retire(&shot, true) && released == 1);
    clipped = 0;
    static dotr_practice_world_frame_t wf;
    static dotr_battle_world_t world;
    dotr_practice_actor_view_t view={.slot=30};
    world_flare_t scope;
    const dotr_practice_frame_buffers_t buffers={
        .actor_coverage={{coverage,sizeof coverage},{color,sizeof color}},
        .tint={color,sizeof color}};
    CHECK(world_flare_begin(&scope,&wf,&buffers,&work)==-ESTALE);
    wf.battle=&world;
    wf.actors.battle=&world.held;
    wf.actors.count=2;
    CHECK(world_flare_begin(&scope,&wf,&buffers,&work)==-ENOSPC);
    wf.actors.count=0;
    CHECK(!world_flare_begin(&scope,&wf,&buffers,&work));
    dotr_model_shot_key_t key={.slot=30,.serial=1};
    CHECK(world_shot_record(&scope,&key)==-ESTALE);
    world.held.views[1]=&view;
    wf.actors.sampled[1]=&model;
    CHECK(world_shot_record(&scope,&key)==-ESTALE);
    world.held.actor_leases[1]=1;
    CHECK(SzEffect_ModelShotTexture2(0,0,a,b));
    CHECK(!dotr_flare_finish(&scope.capture,1) && wf.shot.key.serial);
    CHECK(!dotr_practice_shot_retire(&wf.shot,true));
    tile_depth();
    actor_retry();
    CHECK(!dotr_model_shots_begin(&sink));
    CHECK(SzEffect_ModelShotTexture2(0, 0, a, b));
    CHECK(!dotr_model_shots_end(&sink));
    dotr_practice_tint_t mask={0};
    shot.image.post=post_packets;
    shot.image.post_bytes=sizeof post_packets;
    CHECK(!dotr_practice_tint_mask(&mask,&shot.image));
    CHECK(dotr_practice_tint_mask(&mask,&shot.image)==-EINVAL);
    post_pass=1;
    completed=0;
    CHECK(dotr_practice_tint_render(&shot.image,NULL)==-EAGAIN && post_pass==2);
    completed=1;
    CHECK(!dotr_practice_tint_render(&shot.image,NULL) && post_pass==2);
    matte_pass=1;
    CHECK(!dotr_practice_tint_render(&mask,NULL) && post_pass==2);
    CHECK(!dotr_practice_tint_retire(&mask,true) && !mask.post_bytes);
    CHECK(!dotr_practice_shot_retire(&shot,false) && !shot.image.post);
    matte_pass=post_pass=0;
    bad_ticket = 1;
    CHECK(!dotr_model_shots_begin(&sink));
    CHECK(SzEffect_ModelShotTexture2(0, 0, a, b));
    CHECK(!dotr_model_shots_end(&sink));
    CHECK(dotr_practice_shot_resolve(&shot, ids+1, ids+12, NULL, &img) == -EIO && !img);
    const unsigned before_failure = released;
#ifdef DOTR_BOARD_VQ
    CHECK(before_failure == 7);
#else
    CHECK(before_failure == 6);
#endif
    CHECK(dotr_practice_shot_retire(&shot, true) == -EIO && released == before_failure);
    return shot_result();
}
