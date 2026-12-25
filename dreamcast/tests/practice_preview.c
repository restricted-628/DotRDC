/* Retained Practice panel and the same RTT code used by the editor. */
#include "../graphics/practice_field_preview.c"

volatile unsigned checks, errors;
#define CHECK(c) do { ++checks; if(!(c)) ++errors; } while(0)
static unsigned allocations, renders, waits;
static bool delayed;
static unsigned elapsed;
timer_val_t __dreamcast_get_ticks(void) {
    return (timer_val_t){.secs=elapsed/1000,.ticks=(elapsed%1000)*12500};
}
static _Alignas(32) uint8_t texture[16384], packets[512], original[512];
static _Alignas(32) struct { pvr_poly_hdr_t h; pvr_vertex_t v[3]; } mesh;

int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h,
                          pvr_txr_surface_format_t f, pvr_txr_surface_layout_t l, bool m) {
    CHECK(w == 128 && h == 64 && f == PVR_TXR_SURFACE_RGB565 && l == PVR_TXR_SURFACE_LINEAR && !m);
    ++allocations;
    s->vram = (pvr_ptr_t)texture;
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) { s->vram = NULL; }
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) { return s->vram != NULL; }
void pvr_poly_cxt_txr(pvr_poly_cxt_t *ctx, pvr_list_t list, int f, int w, int h,
                      pvr_ptr_t p, pvr_filter_mode_t mode) {
    CHECK(list == PVR_LIST_TR_POLY && f && w == 128 && h == 64 &&
          p == (pvr_ptr_t)texture && mode == PVR_FILTER_NONE);
    memset(ctx, 0, sizeof(*ctx));
}
void pvr_poly_compile(pvr_poly_hdr_t *h, const pvr_poly_cxt_t *ctx) {
    CHECK(ctx->depth.write == PVR_DEPTHWRITE_DISABLE);
    *h = (pvr_poly_hdr_t){0};
}
int pvr_wait_ready(void) { return 0; }
int pvr_scene_begin_rtt(pvr_ptr_t p, uint32_t w, uint32_t h, uint32_t s) {
    CHECK(p == (pvr_ptr_t)texture && w == 90 && h == 61 && s == 128);
    ++renders;
    return 0;
}
int pvr_scene_set_background_plane(const pvr_background_plane_t *bg) {
    for(unsigned i=0; i<3; ++i) CHECK(bg->vertices[i].color == 0x00335577);
    return 0;
}
void pvr_fog_vertex_color(float r, float g, float b) { CHECK(r == 0 && g == 0 && b == 0); }
int pvr_list_begin(pvr_list_t l) { CHECK(l == PVR_LIST_OP_POLY); return 0; }
int pvr_prim(const void *p, size_t n) { CHECK(p == &mesh && n == sizeof(mesh)); return 0; }
int pvr_list_finish(void) { return 0; }
int dotr_pvr_enter_ordered_pass(void) { return 0; }
int pvr_scene_finish_tracked(pvr_render_ticket_t *t) {
    *t = (pvr_render_ticket_t){7, (pvr_ptr_t)texture, 90, 61, 128, 1};
    return 0;
}
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t, pvr_render_stage_t *s) {
    CHECK(t->id == 7);
    *s = delayed ? PVR_RENDER_STAGE_COMPLETE - 1 : PVR_RENDER_STAGE_COMPLETE;
    return 0;
}
int pvr_render_ticket_wait(const pvr_render_ticket_t *t, pvr_render_stage_t s, unsigned ms) {
    CHECK(t->id == 7 && s == PVR_RENDER_STAGE_COMPLETE && ms);
    ++waits;
    if(delayed) { errno = EAGAIN; return -1; }
    return 0;
}

__attribute__((noinline)) void preview_done(void) { __asm__ volatile(""); }

int main(void) {
    const uint8_t fog[4] = {1,2,3};
    pvr_poly_hdr_t solid = {0};
    solid.m0.list_type = PVR_LIST_TR_POLY;
    solid.m1.depth_write_dis = true;
    mesh.h.m0.hdr_type = PVR_HDR_POLY;
    mesh.h.m0.list_type = PVR_LIST_OP_POLY;
    mesh.h.m2.fog_type = PVR_FOG_VERTEX;
    for(unsigned i=0; i<3; ++i)
        mesh.v[i] = (pvr_vertex_t){.flags = i == 2 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = i == 1 ? 640 : 0, .y = i == 2 ? 448 : 0, .z = 0.125f, .u = 0.25f, .argb = 0xabcdef00};
    const pvr_poly_hdr_t header = mesh.h;
    const dotr_field_packet_buffer_t span = {&mesh, sizeof(mesh), sizeof(mesh)};
    remap_preview(&span);
    CHECK(!memcmp(&header, &mesh.h, sizeof(header)));
    for(unsigned i=0; i<3; ++i) {
        const pvr_vertex_t expected = {.flags = i == 2 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = i == 1 ? 90 : 0, .y = i == 2 ? 61 : 0, .z = 0.125f, .u = 0.25f, .argb = 0xabcdef00};
        CHECK(!memcmp(&mesh.v[i], &expected, sizeof(expected)));
    }
    dotr_practice_preview_t p = {.state=PREVIEW_CAPTURED, .stage_generation=9};
    dotr_practice_preview_capture_t c = {.packets=&mesh, .bytes=sizeof(mesh),
        .stage_generation=9, .background=0xff335577};
    dotr_field_packet_buffer_t ui = {packets, 96+PANEL_QUAD+sizeof(mesh), 96};
    for(unsigned i=0; i<sizeof(original); ++i) original[i] = (uint8_t)i;
    for(unsigned side=0; side<2; ++side) {
        memcpy(packets, original, sizeof(packets));
        c.left = side;
        ui.bytes = 96;
        CHECK(!dotr_practice_preview_finish(&p,&c,fog,&solid,NULL,&ui));
        CHECK(ui.bytes == ui.capacity && !allocations && !renders && !waits);
        CHECK(!memcmp(packets, original, 96));
        CHECK(!memcmp(packets+ui.bytes, original+ui.bytes, sizeof(packets)-ui.bytes));
        pvr_poly_hdr_t h;
        memcpy(&h, packets+96, sizeof(h));
        CHECK(h.m1.depth_cmp == PVR_DEPTHCMP_ALWAYS && !h.m1.depth_write_dis);
        memcpy(&h, packets+96+PANEL_QUAD, sizeof(h));
        CHECK(h.m0.list_type == PVR_LIST_TR_POLY && h.m1.depth_cmp == PVR_DEPTHCMP_GEQUAL &&
              !h.m1.depth_write_dis && h.m2.blend_src == PVR_BLEND_ONE && h.m2.blend_dst == PVR_BLEND_ZERO);
        CHECK(mesh.h.m0.list_type == PVR_LIST_OP_POLY && solid.m1.depth_write_dis);
        for(unsigned i=0; i<3; ++i) {
            pvr_vertex_t v;
            memcpy(&v, packets+128+PANEL_QUAD+32*i, sizeof(v));
            pvr_vertex_t expected = mesh.v[i];
            expected.x += side ? 8.5f : 540.5f;
            expected.y += 354.5f;
            CHECK(!memcmp(&expected, &v, sizeof(v)));
        }
    }
    c.slide = 49;
    CHECK(!fits_panel(&c,fog));
    c.slide = 0;
    c.cutout_bytes = 32;
    CHECK(!fits_panel(&c,fog));
    c.cutout_bytes = 0;
    mesh.v[0].oargb = 0x80000000;
    CHECK(!fits_panel(&c,fog) && fits_panel(&c,c.fog_rgba));
    mesh.v[0].oargb = 0;
    mesh.v[0].x = -1;
    CHECK(!fits_panel(&c,fog));
    mesh.v[0].x = 0;
    memcpy(packets, original, sizeof(packets));
    ui.bytes = 96;
    ui.capacity = 96 + PANEL_QUAD - 1;
    CHECK(dotr_practice_preview_finish(&p,&c,fog,&solid,NULL,&ui) == -ENOSPC);
    ++ui.capacity;
    ++c.stage_generation;
    CHECK(dotr_practice_preview_finish(&p,&c,fog,&solid,NULL,&ui) == -ESTALE);
    --c.stage_generation;
    CHECK(!allocations && !memcmp(packets, original, sizeof(packets)));
    delayed = true;
    CHECK(dotr_practice_preview_finish(&p,&c,fog,&solid,NULL,&ui) == -EAGAIN);
    CHECK(ui.bytes == 96 && !memcmp(packets, original, sizeof(packets)));
    CHECK(dotr_practice_preview_retire(&p,true) == -EAGAIN && p.surface.vram);
    elapsed = 101;
    CHECK(dotr_practice_preview_finish(&p,&c,fog,&solid,NULL,&ui) == -ETIMEDOUT);
    CHECK(ui.bytes==96 && p.surface.vram && !waits);
    delayed = false;
    CHECK(!dotr_practice_preview_finish(&p,&c,fog,&solid,NULL,&ui));
    CHECK(renders == 1 && allocations == 1 && waits == 0 && ui.bytes == ui.capacity);
    CHECK(!memcmp(packets, original, 96));
    CHECK(!dotr_practice_preview_retire(&p,true) && !p.surface.vram);
    preview_done();
    return 0;
}
