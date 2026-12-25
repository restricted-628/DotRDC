/* Real libAFS, SHA, CPU queue owner and PVR layout. Controlled I/O and VRAM. */
#include "viewer_slot.h"
#include "practice_assets.h"
#include "viewer_room.h"
#include "viewer_world.h"
#include "native_world.h"
#include <kos/regfield.h>
#include "dreamcast/viewer_scene.h"
#include "dreamcast/viewer_models.h"
#include "dreamcast/data_afs.h"
#include "dreamcast/file_disc.h"
#include "sha256.h"
#include "model_digest.h"
#include "samples.inc"
#include <errno.h>
#include <string.h>

extern const unsigned char samples[];
static volatile unsigned checks, errors, first_error;
#define CHECK(x) do { ++checks; if(!(x)) { if(!errors) first_error = __LINE__; ++errors; } } while(0)
static _Alignas(32) unsigned char pool[1536*1024], textures[4][65536];
static unsigned cursor, live, allocated, released, reads, pending, corrupt, held, cpu_checks;
static unsigned fail_mesh, raw_freed;
static dotr_viewer_slot_t slot;
static dotr_file_exact_complete_t callback;
static int discard;
static void *context;
#ifdef TEST_VIEWER_ROOM
static dotr_viewer_room_t room_owner;
static dotr_practice_assets_t board;
static unsigned leader_reads;
static unsigned room_bytes, room_reads, room_cpu;
static unsigned stage_end, stage_reads, stage_bytes, stage_backwards, stage_adjacent;

/* The selected stage has 72 members plus eight separate CPU tails. Exclude
 * the subsequent leader traffic, which depends on the chosen pair. */
static void stage_read(unsigned off, unsigned bytes) {
    if(!board.state || stage_reads >= 80) return;
    if(stage_reads < 2) CHECK(bytes == (stage_reads ? 217088u : 339968u));
    if(stage_reads) {
        stage_backwards += off < stage_end;
        stage_adjacent += off == stage_end;
    }
    stage_end = off + bytes;
    stage_bytes += bytes;
    ++stage_reads;
}
static const uint8_t *room_data(unsigned off, unsigned bytes) {
    for(unsigned i = 0; i < sizeof(room_slices)/sizeof(*room_slices); ++i) {
        const struct slice *s = &room_slices[i];
        if(off >= s->off && bytes <= s->bytes && off - s->off <= s->bytes - bytes)
            return samples + s->pos + (off - s->off);
    }
    CHECK(0);
    return samples;
}
#endif

void *__wrap_aligned_alloc(size_t align, size_t size) {
    if(fail_mesh && reads == 4 && !--fail_mesh) return NULL;
    unsigned next = cursor + ((size + 31) & ~31u);
    CHECK(align && !(align & (align - 1)) && align <= 32 && next <= sizeof(pool));
    if(next > sizeof(pool)) return NULL;
    void *p = pool + cursor;
    cursor = next;
    ++live;
    return p;
}
void *__wrap_malloc(size_t size) { return __wrap_aligned_alloc(32, size); }
void *__wrap_calloc(size_t n, size_t size) {
    if(n && size > SIZE_MAX / n) return NULL;
    void *p = __wrap_malloc(n * size);
    return p ? memset(p, 0, n * size) : NULL;
}
void __wrap_free(void *p) {
    if(p) {
        for(unsigned i = DOTR_MONSTER_VIEWER_VERTEX; i <= DOTR_MONSTER_VIEWER_POLYGON; ++i) {
            if(p == slot.assets.cpu[i].data) {
                memset(p, 0xa5, slot.assets.cpu[i].bytes);
                ++raw_freed;
            }
        }
        CHECK(live);
        if(!--live) cursor = 0;
    }
}
int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t bytes) {
#ifdef TEST_VIEWER_ROOM
    if(room_owner.state || board.state) {
        pvr_ptr_t p = (pvr_ptr_t)(0xa4100000u + room_bytes);
        room_bytes += bytes;
        ++allocated;
        return p;
    }
#endif
    CHECK(bytes == 65536 && allocated < 4);
    return (pvr_ptr_t)(0xa4010000u + 65536 * allocated++);
}
void pvr_mem_free(pvr_ptr_t p) {
    CHECK(p && !slot.direct.request && !held);
    ++released;
}
static int verify(const void *p, size_t size, const uint8_t *digest) {
    dotr_ram_sha256_t h;
    uint8_t actual[32];
    dotr_ram_sha256_init(&h);
    dotr_ram_sha256_update(&h, p, size);
    dotr_ram_sha256_final(&h, actual);
    ++cpu_checks;
    return !memcmp(actual, digest, 32);
}
int dotr_disc_read_prefix(const char *path, unsigned bytes, void *p, unsigned n) {
#ifdef TEST_VIEWER_ROOM
    if(!strcmp(path, "DATA/MODEL.AFS")) {
        CHECK(bytes == 21313536 && n == room_slices[0].bytes);
        memcpy(p, room_data(0, n), n);
        return 1;
    }
#endif
    CHECK(!strcmp(path, "DATA/MONSTER.AFS") && bytes == 484638720 && n == slices[0].bytes);
    memcpy(p, samples, n);
    return 1;
}
int dotr_file_read_exact_sectors(const char *path, unsigned size, unsigned off, void *dst,
        unsigned bytes, dotr_file_exact_complete_t cb, void *ctx, uint32_t *ticket) {
#ifdef TEST_VIEWER_ROOM
    if(!strcmp(path, "DATA/MODEL.AFS")) {
        CHECK(!callback && size == 21313536 && bytes && !(bytes & 2047) && bytes <= size-off);
        stage_read(off, bytes);
        memcpy(dst, room_data(off, bytes), bytes);
        ++room_cpu;
    } else
#endif
    {
        CHECK(!callback && !strcmp(path, "DATA/MONSTER.AFS") && size == 484638720);
        CHECK(slot.member < DOTR_VIEWER_CPU_MEMBERS);
        const struct slice *s = slices + 1 + slot.member;
        if(off < s->off || bytes > s->bytes || off - s->off > s->bytes - bytes) return -EINVAL;
        memcpy(dst, samples + s->pos + (off - s->off), bytes);
    }
    discard = 0;
    callback = cb;
    context = ctx;
    pending = bytes;
    *ticket = 1;
    return 0;
}
int dotr_file_cancel_exact(uint32_t ticket) {
    CHECK(ticket == 1 && callback);
    discard = 1;
    return 0;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t size,
        size_t off, void *dst, size_t bytes, size_t capacity) {
    CHECK(!r->request && !callback && !slot.destination && !slot.read_generation);
#ifdef TEST_VIEWER_ROOM
    if(!strcmp(path, "/cd/DATA/MODEL.AFS")) {
        CHECK(size == 21313536 && capacity == bytes && (uintptr_t)dst >= 0xa4100000u);
        stage_read(off, bytes);
        if(board.state) {
            const unsigned end = sizeof(room_slices)/sizeof(*room_slices);
            if(off == room_slices[end-2].off || off == room_slices[end-1].off) {
                CHECK(bytes == 65536 && leader_reads < 2 && off == room_slices[end-2+leader_reads].off);
                ++leader_reads;
            }
        }
        *r = (dotr_vram_read_t){.request=dst, .destination=(void *)room_data(off, bytes), .bytes=bytes};
        ++room_reads;
        return 0;
    }
#endif
    CHECK(!strcmp(path, "/cd/DATA/MONSTER.AFS") && size == 484638720);
    const struct slice *s = slices + 1 + slot.member;
    unsigned image = slot.member - DOTR_VIEWER_CPU_MEMBERS;
    CHECK(dst == slot.assets.surface[image].vram && bytes == 65536 && capacity >= bytes);
    CHECK(off == s->off && bytes == s->bytes);
    memcpy(textures[image], samples + s->pos, bytes);
    if(corrupt) textures[image][bytes-1] ^= 1;
    *r = (dotr_vram_read_t){.request=dst, .destination=textures[image], .bytes=bytes};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t v) {
    CHECK(r->request && !v);
    if(held) return -EAGAIN;
    int status = r->cancelled ? -ECANCELED : 0;
    *r = (dotr_vram_read_t){0};
    return status;
}

static int pump(int stop_at_first_texture) {
    for(unsigned i = 0; i < 160; ++i) {
        int result = dotr_viewer_slot_poll(&slot, 7);
        if(callback) {
            dotr_file_exact_complete_t cb = callback;
            callback = NULL;
            cb(context, 1, pending);
        }
        if(result != -EAGAIN || (stop_at_first_texture && slot.direct.request))
            return result;
    }
    return -ETIMEDOUT;
}
static void start(void) {
    CHECK(!live && allocated == released && !slot.direct.request);
    allocated = released = reads = cpu_checks = raw_freed = 0;
    CHECK(!dotr_viewer_slot_begin(&slot, 0, 0, 7, verify));
}
static void packets(const dotr_practice_model_draw_t *draw) {
    static dotr_model_vertex_t vertices[8192];
    static bool visible[8192];
    static _Alignas(32) unsigned char lists[2][1024*1024];
    const size_t count = draw->mesh.projected_count;
    CHECK(count && count <= 8192 && draw->mesh.cache->strip_count);
    if(count > 8192) return;
    for(unsigned i = 0; i < count; ++i) {
        vertices[i].screen[0] = i;
        vertices[i].screen[1] = 32;
        vertices[i].q = 1;
        visible[i] = true;
    }
    dotr_field_packet_buffer_t op = {lists[0], 32, 0}, pt = {lists[1], 32, 0};
    CHECK(dotr_retained_field_emit_split(&draw->mesh, vertices, visible, draw->materials,
                                        16, &op, &pt) == -ENOSPC);
    CHECK(!op.bytes && !pt.bytes);
    op.capacity = pt.capacity = sizeof(lists[0]);
    CHECK(!dotr_retained_field_emit_split(&draw->mesh, vertices, visible, draw->materials,
                                         16, &op, &pt));
    CHECK(op.bytes + pt.bytes >= draw->mesh.cache->vertex_count * sizeof(pvr_vertex_t));
    CHECK((pt.bytes != 0) == draw->has_cutout);
    const pvr_vertex_t *first = (const void *)((draw->materials[0]->m0.list_type == PVR_LIST_PT_POLY
                                                ? lists[1] : lists[0]) + 32);
    CHECK(first->x == draw->mesh.cache->source_indices[0] && first->y == 48 && first->z == 1);
}
/* Nonzero sentinels exercise every component the room loops should preserve.
 * Only slot capture and projection are controlled here; packets() above runs
 * the real emitter against the authenticated monster cache. */
const float D_00291460[4] = {13, 0, 27, 1};
const int D_00291470[4] = {31, 0, 42, 0};
static unsigned prepared, placements, refuse;
static int loading, selected;
int SzModel_IsModelLoading(int id) { return id == loading; }
int SzModel_IsModelDisp(int id) { return id == 29 || (id >= 34 && id <= 38); }
int16_t SzModel_GetModelNo(int id) { CHECK(id == 29); return selected; }
#ifdef TEST_VIEWER_ROOM
uint8_t duelState[0xd36];
const float D_00291480[4] = {99, 1, 2, 3};
float cardViewerLight[12];
static float target[4] = {12, 5, 17, 1}, origin[4] = {8, 9, 10, 1};
static unsigned fits, follows;
int SzDuel_Xax2New(int xax) { CHECK(xax == 0); return 123; }
int SzDuel_GetCamDist(int card) { CHECK(card == 123); return 450; }
int SzModel_SetPos(int id, const float *pos) {
    CHECK(id == 29 && pos[3] == 1);
    for(int i = 0; i < 3; ++i)
        CHECK(pos[i] == -slot.assets.skeleton[1].translation[i] / slot.assets.translation_factor);
    ++fits;
    return 1;
}
int SzView_SetLookSP(int id, const float *p) {
    CHECK(!id && p[0] == 450 && p[1] == 1 && p[2] == 2 && p[3] == 3);
    return 1;
}
int SzView_GetSP(int id) { CHECK(!id); return (int)origin; }
int SzView_SetPointLight(int id, int index, int p) {
    CHECK(!id && index == 4 && p == (int)cardViewerLight);
    CHECK(!memcmp(cardViewerLight + 4, origin, sizeof(origin)));
    CHECK(cardViewerLight[8] == 450 && cardViewerLight[9] == 900);
    return 1;
}
int SzView_GetCP(int id) { CHECK(!id); return (int)target; }
int SzView_SetCP(int id, const float *cp) {
    CHECK(!id && cp[0] == 12 && cp[2] == 17 && cp[3] == 1);
    ++follows;
    memcpy(target, cp, sizeof(target));
    return 1;
}
#endif
int __wrap_dotr_practice_model_capture(dotr_practice_model_state_t *out,
        const dotr_practice_model_draw_t *model, const dotr_practice_draw_view_t *view,
        dotr_practice_model_work_t *work) {
    static const unsigned order[] = {38, 36, 37, 34, 35, 29};
    CHECK(view && work && prepared < 6 && model->asset->slot == order[prepared]);
    ++prepared;
    *out = (dotr_practice_model_state_t){.model=model};
    if(model->asset->slot == 29 && work->project.pose)
        out->motion.kind = DOTR_MODEL_FLOAT;
    return 0;
}
int __wrap_dotr_practice_opaque_append_split(const dotr_practice_model_state_t *state,
        const dotr_practice_draw_view_t *view, const float pos[3], const int rot[3],
        dotr_practice_model_work_t *work, float y, dotr_field_packet_buffer_t *op,
        dotr_field_packet_buffer_t *pt) {
    const unsigned n = placements++, id = state->model->asset->slot;
    CHECK(view && work && y == 16 && pt);
    if(n < 151) {
        CHECK(pos && pos[0] == 13 && pos[2] == 27);
        if(n < 11)
            CHECK(id == 38 && pos[1] == 2500 - 500 * (int)n && !rot);
        else if(n < 143)
            CHECK(id == 36 && pos[1] == 2500 - 500 * (int)((n-11)/12) && rot &&
                  rot[0] == 31 && rot[1] == (int)((n-11)%12)*65536/12 && rot[2] == 42);
        else if(n < 149)
            CHECK(id == 37 && pos[1] == 0 && rot && rot[1] == (int)(n-143)*65536/6);
        else
            CHECK(id == 34 + n-149 && pos[1] == -500 && !rot);
    } else {
        CHECK(n == 151 && id == 29 && state->model == slot.assets.draw && !pos && !rot);
        if(work->project.pose) {
            float *center = work->project.pose[1].position_basis + 12;
            center[0] = 2; center[1] = 4; center[2] = 5010; center[3] = 1;
        }
    }
    op->bytes += 32;
    return placements == refuse ? -ENOSPC : 0;
}

int __wrap_dotr_practice_model_project(const dotr_practice_model_state_t *state,
        const dotr_practice_draw_view_t *view, const float pos[3], const int rot[3],
        dotr_practice_model_work_t *work) {
    unsigned n = placements++;
    CHECK(state->model->animated_cells && view && pos && rot);
    if(n != 11 && n != 143) return 0;
    static dotr_model_vertex_t projected[400];
    static bool visible[400];
    CHECK(state->model->mesh.projected_count <= 400);
    memset(visible, 1, sizeof(visible));
    work->project.vertices = projected;
    work->project.accepted = visible;
    return 1;
}
static void scene(void) {
    static dotr_practice_model_asset_t assets[5];
    static dotr_practice_model_draw_t models[5];
    static dotr_practice_draw_view_t view;
    static dotr_practice_model_work_t work;
    static _Alignas(32) unsigned char buffers[3][8192];
    dotr_viewer_frame_t frame = {.opaque={buffers[0], 8192, 32}, .cutout={buffers[1], 8192, 0},
                                 .translucent={buffers[2], 8192, 0}};
    const dotr_practice_model_draw_t *room[5] = {0};
    CHECK(dotr_viewer_capture(&frame, &slot, 0, 7, room, &view, &work) == -ENODATA);
    for(unsigned i = 0; i < 5; ++i) {
        assets[i].slot = 34 + i;
        models[i].asset = &assets[i];
        room[i] = &models[i];
    }
    loading = 37;
    CHECK(dotr_viewer_capture(&frame, &slot, 0, 7, room, &view, &work) == -EAGAIN);
    loading = 29;
    CHECK(dotr_viewer_capture(&frame, &slot, 0, 7, room, &view, &work) == -EAGAIN);
    loading = 0;
    selected = 1;
    CHECK(dotr_viewer_capture(&frame, &slot, 0, 7, room, &view, &work) == -ESTALE);
    CHECK(dotr_viewer_capture(&frame, &slot, 1, 7, room, &view, &work) == -ESTALE);
    selected = 0;
    frame.cutout.packets = buffers[0];
    CHECK(dotr_viewer_capture(&frame, &slot, 0, 7, room, &view, &work) == -EINVAL);
    frame.cutout.packets = buffers[1];
    CHECK(!prepared && !placements && !frame.lease);
    refuse = 17;
    CHECK(dotr_viewer_capture(&frame, &slot, 0, 7, room, &view, &work) == -ENOSPC);
    CHECK(placements == 17 && prepared == 2 && frame.opaque.bytes == 32 && !frame.lease);
    placements = prepared = refuse = 0;
    CHECK(!dotr_viewer_capture(&frame, &slot, 0, 7, room, &view, &work));
    CHECK(placements == 152 && prepared == 6 && frame.opaque.bytes == 153*32 && frame.lease);
    for(int i = 0; i < 10; ++i) {
        const dotr_viewer_fade_t *f = &frame.fades[i];
        CHECK(f->position[1] == (i < 5 ? 1 : -1)*(2500-(i%5)*100) && f->alpha == 16 &&
              f->width == 1500 && f->depth == 1500 && f->position[3] == 1);
    }
    CHECK(dotr_viewer_capture(&frame, &slot, 0, 7, room, &view, &work) == -EBUSY);
    CHECK(!dotr_viewer_slot_release(&slot, frame.lease));
}
#ifdef TEST_VIEWER_ROOM
static dotr_viewer_mode_t mode;
static unsigned reserved, published, retired;
int dotr_szmodel_viewer_reserve(unsigned xax) {
    if(xax) return -ENOENT;
    CHECK(reserved == retired);
    ++reserved;
    return 0;
}
int dotr_szmodel_viewer_publish(unsigned xax, const float pivot[3], const dotr_model_node_sphere_t *const roots[6],
                                const uint32_t nodes[6], const uint32_t frames[6]) {
    const unsigned references[] = {131,1,2,11,3,2};
    const unsigned expected[] = {61,0,601,151,4001,601};
    CHECK(!xax && reserved == retired + 1 && !published && !callback && raw_freed == 2);
    CHECK(pivot == slot.assets.draw->source.center_offset);
    for(int i = 0; i < 6; ++i)
        CHECK(roots[i] && roots[i]->radius > 0 && nodes[i] == references[i] && frames[i] == expected[i]);
    ++published;
    return 0;
}
int dotr_szmodel_viewer_retire(unsigned xax) {
    CHECK(!xax && !live && reserved == retired + 1);
    ++retired;
    return 0;
}
static int room_pump(int stop) {
    for(unsigned n = 0; n < 300; ++n) {
        int rc = mode.monster ? dotr_viewer_poll() : dotr_viewer_room_poll(&room_owner, 7);
        if(callback) {
            if(stop) return -EAGAIN;
            dotr_file_exact_complete_t cb = callback;
            callback = NULL;
            cb(context, 1, pending);
        }
        if(rc != -EAGAIN) return rc;
    }
    return -ETIMEDOUT;
}
static volatile int room_result;
static const dotr_native_world_renderer_t *display;
static dotr_practice_draw_view_t applied;
static unsigned epoch = 7, clocks;
static uint32_t medium_now(void) { return epoch; }
static int resumed;
static int resume(void) { ++resumed; return 0; }
int dotr_native_world_switch(const dotr_native_world_renderer_t *r) {
    if(!r) {
        int rc = display->close();
        if(!rc) display = NULL;
        return rc;
    }
    CHECK(!display && r->tile_major && r->vertex_buffer_bytes == 1052672);
    display = r;
    return 0;
}
int dotr_rhview_capture_model_view(dotr_model_view_t *out) { *out = applied.view; return 1; }
int dotr_rhview_model_volume(dotr_model_volume_t *out) { *out = applied.volume; return 1; }
int8_t SzModel_GetAnim(int id) { CHECK(id == 36 + (int)(clocks++ % 2)); return 0; }
int SzModel_GetPauseFlag(int id) { return id == 37; }
int SzModel_GetStoneFlag(int id) { CHECK(id == 36); return 0; }

static const dotr_viewer_bank_t *expected_bank;
static unsigned submitted;
int dotr_native_world_submit_letterboxed(const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],
                                         const dotr_fade_color_t *fades, size_t count,
                                         pvr_render_ticket_t *ticket) {
    const dotr_viewer_frame_t *frame = &expected_bank->frame;
    CHECK(spans[DOTR_WORLD_OPAQUE].packets == frame->opaque.packets &&
          spans[DOTR_WORLD_OPAQUE].bytes == frame->opaque.bytes);
    CHECK(spans[DOTR_WORLD_CUTOUT].packets == frame->cutout.packets &&
          spans[DOTR_WORLD_CUTOUT].bytes == frame->cutout.bytes);
    CHECK(spans[DOTR_WORLD_ORDERED_FIELD].packets == frame->translucent.packets &&
          spans[DOTR_WORLD_ORDERED_FIELD].bytes == frame->translucent.bytes);
    CHECK(!spans[DOTR_WORLD_SORTED_WORLD].bytes && !spans[DOTR_WORLD_ORDERED_UI].bytes);
    CHECK(count == 1 && fades[0].opacity == 32);
    *ticket = (pvr_render_ticket_t){.id=++submitted};
    return 0;
}

static void board_packets(const dotr_viewer_bank_t *bank, const dotr_model_view_t *view) {
    const uint8_t *base = (const uint8_t *)bank->frame.translucent.packets + 30*32;
    const pvr_poly_hdr_t *invert = (const void *)base, *add = (const void *)(base + 5*32);
    CHECK(invert->m0.list_type == PVR_LIST_TR_POLY && add->m0.list_type == PVR_LIST_TR_POLY);
    CHECK(FIELD_GET(invert->mode1,PVR_TA_PM1_DEPTHCMP) == PVR_DEPTHCMP_ALWAYS);
    CHECK(FIELD_GET(invert->mode1,PVR_TA_PM1_DEPTHWRITE) == PVR_DEPTHWRITE_DISABLE);
    CHECK(FIELD_GET(invert->mode2,PVR_TA_PM2_SRCBLEND) == PVR_BLEND_INVDESTCOLOR);
    CHECK(FIELD_GET(invert->mode2,PVR_TA_PM2_DSTBLEND) == PVR_BLEND_ZERO);
    CHECK(FIELD_GET(add->mode1,PVR_TA_PM1_DEPTHCMP) == PVR_DEPTHCMP_GEQUAL);
    CHECK(FIELD_GET(add->mode1,PVR_TA_PM1_DEPTHWRITE) == PVR_DEPTHWRITE_DISABLE);
    CHECK(FIELD_GET(add->mode2,PVR_TA_PM2_SRCBLEND) == PVR_BLEND_ONE);
    CHECK(FIELD_GET(add->mode2,PVR_TA_PM2_DSTBLEND) == PVR_BLEND_ONE);
    CHECK(!memcmp(base, base + 66*32, 5*32));
    const pvr_vertex_t *mask = (const void *)(base + 32);
    const pvr_vertex_t *v = (const void *)(base + 6*32);
    for(int i = 0; i < 60; ++i) {
        int board = i/6, corner = ((int[]){0,1,2,0,2,3})[i%6];
        float z = 5000 + (board < 5 ? 1 : -1)*(2500-(board%5)*100);
        float x = 320 + (13 + (corner == 1 || corner == 2 ? 1500 : -1500))*300/z;
        float y = 240 - (27 + (corner >= 2 ? 1500 : -1500))*300/z;
        CHECK(v[i].argb == 0xff101010u && v[i].z == 1.0f/z);
        CHECK(v[i].flags == (i%3 == 2 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX));
        CHECK(__builtin_fabsf(v[i].x-x) < 0.001f && __builtin_fabsf(v[i].y-y) < 0.001f);
        CHECK(mask[0].x < v[i].x && mask[0].y < v[i].y && mask[3].x > v[i].x && mask[3].y > v[i].y);
    }
    /* Only one plane survives the near test. Clip it to the viewport. */
    static _Alignas(32) uint8_t scratch[4096];
    dotr_viewer_frame_t f = bank->frame;
    f.translucent = (dotr_field_packet_buffer_t){scratch,sizeof(scratch),32};
    dotr_model_view_t camera = *view;
    camera.near_depth = 7450;
    camera.view_to_screen[0][0] = camera.view_to_screen[1][1] = 1700;
    CHECK(!dotr_viewer_append_fades(bank->view.materials,&camera,&f));
    CHECK(f.translucent.bytes > 12*32 && f.translucent.bytes <= (12+42)*32);
    for(size_t i = 7*32; i + 5*32 < f.translucent.bytes; i += 32) {
        const pvr_vertex_t *p = (const void *)(scratch + i);
        CHECK(p->z == 1.0f/7500 && p->x >= -0.01f && p->x < 640.01f &&
              p->y >= 15.99f && p->y < 464.01f);
    }
    camera.near_depth = 7600;
    f.translucent.bytes = f.translucent.capacity = 32;
    CHECK(!dotr_viewer_append_fades(bank->view.materials,&camera,&f) && f.translucent.bytes == 32);
    camera.near_depth = 0;
    CHECK(dotr_viewer_append_fades(bank->view.materials,&camera,&f) == -EDOM);
    CHECK(!memcmp(scratch, (uint8_t[32]){0}, 32));
}
static void room_test(void) {
    static dotr_practice_draw_view_t view;
    static dotr_practice_model_work_t work;
    static _Alignas(32) unsigned char storage[3][65536];
    dotr_viewer_frame_t frame = {.opaque={storage[0],65536,0}, .cutout={storage[1],65536,0},
                                 .translucent={storage[2],32,0}};
    dotr_viewer_room_view_t v;
    dotr_viewer_host_t host = {
        .room=&room_owner, .slot=&slot, .mode=&mode, .work=&work,
        .medium=medium_now, .verify=verify, .resume=resume,
    };
    for(int i = 0; i < 3; ++i)
        host.lists[i] = (dotr_field_packet_buffer_t){storage[i]+32768,32768,0};
    CHECK(!dotr_viewer_enter(&host,0) && !display->accepts(7) && !mode.monster);
    CHECK(dotr_viewer_poll() == -EAGAIN && mode.monster && !display->accepts(7));
    CHECK(dotr_viewer_mode_begin(&mode,&room_owner,&slot,0,7,verify) == -EBUSY);
    for(int i = 0; i < 80 && !room_owner.state; ++i) {
        CHECK(dotr_viewer_poll() == -EAGAIN && !published);
        if(callback) {
            dotr_file_exact_complete_t cb = callback;
            callback = NULL;
            cb(context,1,pending);
        }
    }
    CHECK(room_owner.state && raw_freed == 2 && reads == 4);
    CHECK(dotr_viewer_room_poll(&room_owner, 8) == -ESTALE);
    CHECK(dotr_viewer_room_acquire(&room_owner, 7, &v) == -EAGAIN);
    room_result = room_pump(0);
    CHECK(!room_result);
    if(room_result) return;
    CHECK(!dotr_viewer_poll() && published == 1 && display->accepts(7));
    CHECK(room_reads == 7 && room_bytes == 507904);
    /* CPU reads split full sectors from the final authenticated tail. */
    CHECK(room_cpu == 41);
    CHECK(!dotr_viewer_room_acquire(&room_owner, 7, &v));
    const unsigned motion_frames[] = {0,601,151,4001,601};
    unsigned strips = 0;
    for(unsigned i = 0; i < 5; ++i) {
        CHECK(v.models[i]->asset->slot == 34+i && v.models[i]->asset->motion[0].frames == motion_frames[i]);
        strips += v.models[i]->mesh.cache->strip_count;
    }
    CHECK(strips == 542);
    for(unsigned i = 0; i < 9; ++i) {
        CHECK(!dotr_viewer_room_texture_load(&room_owner, 36, 0, 0, &frame.cell[0]));
        CHECK(frame.cell[0] == i%4);
    }
    CHECK(!dotr_viewer_room_texture_load(&room_owner, 36, 0, 1, &frame.cell[0]) && !frame.cell[0]);
    CHECK(!dotr_viewer_room_texture_load(&room_owner, 36, 0, 0, &frame.cell[0]) && frame.cell[0] == 1);
    CHECK(!dotr_viewer_room_texture_load(&room_owner, 37, 0, 0, &frame.cell[1]) && !frame.cell[1]);
    placements = prepared = 0;
    CHECK(dotr_viewer_capture(&frame, &slot, 0, 7, v.models, &view, &work) == -ENOSPC);
    CHECK(!frame.lease && !frame.translucent.bytes && !frame.opaque.bytes && !frame.cutout.bytes);
    placements = prepared = 0;
    frame.translucent.capacity = 65536;
    CHECK(!dotr_viewer_capture(&frame, &slot, 0, 7, v.models, &view, &work));
    CHECK(frame.lease && prepared == 6 && placements == 152 && frame.cutout.bytes);
    CHECK(frame.translucent.bytes == 30*32);
    CHECK(!memcmp(storage[2], v.models[2]->animated_cells+1, 32));
    CHECK(!memcmp(storage[2]+25*32, v.models[3]->animated_cells, 32));
    for(unsigned i = 1; i < 30; ++i) {
        if(i == 25) continue;
        const pvr_vertex_t *vtx = (const void *)(storage[2] + i*32);
        CHECK(vtx->u == 0.0f || vtx->u == 1.0f);
        CHECK(vtx->v >= 0.0f && vtx->v <= 1.0f);
    }
    CHECK(!dotr_viewer_slot_release(&slot, frame.lease));
    CHECK(!dotr_viewer_room_release(&room_owner, v.lease));
    CHECK(dotr_viewer_room_release(&room_owner, v.lease) == -ESTALE);

    static dotr_model_pose_t pose[2];
    work.project.pose = pose;
    work.project.pose_capacity = 2;
    view.view = (dotr_model_view_t){
        .world_to_view={{1,0,0,0},{0,0,1,0},{0,-1,0,0},{0,0,5000,1}},
        .view_to_screen={{300,0,0,0},{0,300,0,0},{320,224,0,1},{0,0,1,0}},
        .screen_to_world_y={0,0,-5000,1},
        .width=640, .height=448, .near_depth=1, .far_depth=8000,
    };
    dotr_viewer_bank_t a = {0}, b = {0};
    unsigned cells[2] = {1,0};
    dotr_field_packet_buffer_t lists[] = {{storage[0],65536,0},{storage[1],65536,0},
                                          {storage[2],32,0}};
    selected = 1;
    CHECK(dotr_viewer_bank_begin(&a,&room_owner,&slot,0,7,cells,NULL) == -ESTALE);
    selected = 0;
    loading = 29;
    CHECK(dotr_viewer_bank_begin(&a,&room_owner,&slot,0,7,cells,NULL) == -EAGAIN);
    loading = 0;
    CHECK(!fits && !duelState[0xd35] && !a.view.lease);
    CHECK(!dotr_viewer_bank_begin(&a,&room_owner,&slot,0,7,cells,NULL));
    CHECK(fits == 1 && duelState[0xd35] && !follows);
    CHECK(dotr_viewer_bank_begin(&a,&room_owner,&slot,0,7,cells,NULL) == -EBUSY);
    CHECK(dotr_viewer_bank_record(&a,8,lists,&view,&work) == -ESTALE);
    placements = prepared = 0;
    CHECK(dotr_viewer_bank_record(&a,7,lists,&view,&work) == -ENOSPC);
    CHECK(!a.frame.lease && a.monster_lease && a.view.lease);
    CHECK(dotr_viewer_bank_begin(&b,&room_owner,&slot,0,7,cells,&a) == -ESTALE);
    /* Room prefix, two 5-record masks, add header and 20 triangles.
     * A short destination must not publish a partial subtract run. */
    lists[2].capacity = (30+11+60)*32 - 1;
    placements = prepared = 0;
    CHECK(dotr_viewer_bank_record(&a,7,lists,&view,&work) == -ENOSPC);
    CHECK(placements == 152 && !a.frame.lease && !a.frame.translucent.bytes);
    ++lists[2].capacity;
    placements = prepared = 0;
    CHECK(!dotr_viewer_bank_record(&a,7,lists,&view,&work));
    CHECK(a.frame.has_center && a.frame.center_y == 10 && fits == 1 && !follows);
    CHECK(a.frame.translucent.bytes == (30+11+60)*32);
    board_packets(&a, &view.view);
    pvr_render_ticket_t ticket;
    const dotr_fade_color_t fade = {.opacity=32};
    expected_bank = &a;
    CHECK(!dotr_viewer_bank_submit(&a,&fade,1,&ticket) && ticket.id == 1);
    CHECK(!dotr_viewer_bank_submit(&a,&fade,1,&ticket) && ticket.id == 2);
    CHECK(placements == 152 && fits == 1 && !follows);
    CHECK(dotr_viewer_bank_record(&a,7,lists,&view,&work) == -EBUSY);
    CHECK(!dotr_viewer_bank_begin(&b,&room_owner,&slot,0,7,cells,&a));
    CHECK(fits == 1 && follows == 1 && target[1] == 6);
    for(int i = 0; i < 3; ++i)
        lists[i] = (dotr_field_packet_buffer_t){storage[i]+32768,32768,0};
    placements = prepared = 0;
    CHECK(!dotr_viewer_bank_record(&b,7,lists,&view,&work));
    CHECK(a.frame.lease != b.frame.lease && a.view.lease != b.view.lease);
    const float down = -20, near = 5.25f;
    CHECK(!dotr_viewer_apply_camera(0,slot.assets.draw->source.center_offset,&down) && target[1] == 5);
    CHECK(!dotr_viewer_apply_camera(0,slot.assets.draw->source.center_offset,&near) && target[1] == near);
    CHECK(!dotr_viewer_bank_release(&b));
    CHECK(dotr_viewer_bank_release(&b) == -EINVAL);
    CHECK(!dotr_viewer_bank_release(&a));
    CHECK(dotr_viewer_bank_submit(&a,&fade,1,&ticket) == -ESTALE && submitted == 2);

    /* Two display banks and an incoming capture share only the work arenas. */
    applied = view;
    CHECK(dotr_viewer_world_switch(&mode,medium_now,lists,&work) == -EBUSY);
    CHECK(display->accepts(7) && !display->accepts(1) && !display->accepts(11));
    const void *frames[3] = {0};
    const unsigned last_follow = follows;
    CHECK(display->capture(7,&frames[0]) == -EINVAL);
    for(unsigned i = 0; i < 3; ++i) {
        prepared = placements = 0;
        CHECK(!display->before_view(7) && display->before_view(7) == -EBUSY);
        CHECK(!display->capture(7,&frames[i]) && frames[i]);
        const dotr_viewer_bank_t *saved = frames[i];
        CHECK(saved->cells[0] == (2+i)%4 && !saved->cells[1]);
        CHECK(saved->frame.translucent.packets != lists[2].packets);
        CHECK(saved->frame.opaque.capacity == saved->frame.opaque.bytes);
        CHECK(placements == 152 && prepared == 6 && clocks == 2*(i+1));
        memset(lists[2].packets,0xcc,lists[2].capacity);
    }
    CHECK(display->before_view(7) == -EBUSY && follows == last_follow+2);
    expected_bank = frames[0];
    board_packets(frames[0],&view.view);
    CHECK(!display->submit(frames[0],&fade,1,&ticket) && ticket.id == 3);
    CHECK(!display->submit(frames[0],&fade,1,&ticket) && ticket.id == 4);
    CHECK(follows == last_follow+2 && clocks == 6);
    display->release(frames[1]);
    CHECK(display->submit(frames[1],&fade,1,&ticket) == -ESTALE);
    display->release(frames[0]);
    CHECK(!display->before_view(7));
    CHECK(!dotr_viewer_room_acquire(&room_owner,7,&v));
    epoch = 8;
    CHECK(display->capture(7,&frames[0]) == -ESTALE && !frames[0] && clocks == 6);
    CHECK(dotr_viewer_leave() == -EAGAIN && !released && retired == 1);
    CHECK(dotr_viewer_restore(&host) == -EINVAL && !resumed);
    display->release(frames[2]);
    CHECK(dotr_viewer_leave() == -EAGAIN && !released && retired == 1);
    CHECK(dotr_viewer_mode_poll(&mode,7) == -EINVAL);
    CHECK(dotr_viewer_mode_close(&mode) == -EAGAIN && !released && retired == 1);
    CHECK(!dotr_viewer_room_release(&room_owner,v.lease));
    CHECK(!dotr_viewer_leave() && released == 11 && retired == 2 && !display);
    CHECK(!dotr_viewer_restore(&host) && resumed == 1);
    host.lists[0] = host.lists[1];
    CHECK(dotr_viewer_enter(&host,0) == -EINVAL && !display);
    CHECK(dotr_viewer_mode_poll(&mode,7) == -EINVAL);
}
#endif
#ifdef TEST_VIEWER_ROOM
static void board_test(void) {
    for(int i=0; i<21; ++i)
        for(int j=100; j<121; ++j)
            CHECK(dotr_practice_assets_support_leaders((int[]){i,j}));
    const int invalid[][2] = {{-1,100},{21,100},{1,99},{1,121},{100,1},{999,999}};
    for(unsigned i=0; i<sizeof(invalid)/sizeof(*invalid); ++i)
        CHECK(dotr_practice_assets_begin_selected(&board,7,verify,invalid[i]) == -ENOENT && !board.state);
    const int pair[] = {20,120};
    room_bytes = 0;
    CHECK(!dotr_practice_assets_begin_selected(&board,7,dotr_model_sha256,pair));
    int status = -EAGAIN;
    unsigned first_cache_polls = 0;
    for(int i=0; i<512 && status==-EAGAIN; ++i) {
        status = dotr_practice_assets_poll(&board,7);
        if(stage_reads == 1 && !callback) ++first_cache_polls;
        if(callback) {
            dotr_file_exact_complete_t cb = callback;
            callback = NULL;
            cb(context,1,pending);
        }
    }
    CHECK(!status && leader_reads==2);
    CHECK(first_cache_polls == 11); /* 339840 logical bytes, 32 KiB per turn */
    CHECK(stage_reads == 80 && stage_bytes == 1388544);
    CHECK(stage_backwards == 3 && stage_adjacent == 47);
    CHECK(!dotr_practice_assets_begin_selected(&board,7,dotr_model_sha256,pair));
    CHECK(dotr_practice_assets_begin_selected(&board,7,verify,(int[]){1,100})==-EBUSY);
    uint32_t lease = 0;
    CHECK(!dotr_practice_assets_acquire(&board,7,&lease));
    const dotr_practice_model_asset_t *a = dotr_practice_assets_model(&board,lease,5);
    const dotr_practice_model_asset_t *b = dotr_practice_assets_model(&board,lease,6);
    CHECK(a && b && a->geometry && a->geometry==b->geometry);
    CHECK(dotr_practice_assets_close(&board)==-EAGAIN);
    CHECK(!dotr_practice_assets_release(&board,lease));
    CHECK(!dotr_practice_assets_close(&board) && !live && allocated==released);
}
#endif

__attribute__((noinline)) void viewer_result(void) { __asm__ volatile(""); }
int main(void) {
    const dotr_viewer_assets_t *view = NULL;
    uint32_t lease;
    CHECK(!dotr_data_afs_mount());
    CHECK(dotr_viewer_slot_begin(&slot, 0, 1, 7, verify) == -ENOENT);
    start();
    CHECK(!pump(0));
    CHECK(cpu_checks == 7 && reads == 4 && allocated == 4 && !released);
    CHECK(dotr_viewer_slot_begin(&slot, 0, 0, 7, verify) == DOTR_VIEWER_WARM);
    CHECK(!dotr_viewer_slot_acquire(&slot, 7, &view, &lease));
    CHECK(view && view->node_count == 131 && view->idle_tracks && view->node_bounds);
    if(!view || !view->draw) goto done;
    CHECK(view->draw && view->draw->packed && view->draw->asset->slot == 29);
    CHECK(view->draw->asset->motion[0].frames == 61 && view->draw->asset->motion[0].channels == 2);
    CHECK(view->draw->asset->textures.table.binding_count == 4);
    /* Physical 0 has 1,224 natural spans (9,792 bytes), before any SDK
     * batch boundaries. It must fall back rather than exceed 8 KiB. */
    CHECK(view->draw->packed->topology.model.sample_count==3873);
    CHECK(!view->draw->packed->topology.runs && !view->draw->packed->topology.run_count);
    CHECK(raw_freed == 2);
    for(unsigned i = 0; i < 4; ++i) {
        CHECK(slot.bindings[i].identifier == i && slot.bindings[i].surface == &view->surface[i]);
        CHECK(view->surface[i].vram == (pvr_ptr_t)(0xa4010000u + 65536 * i));
    }
    CHECK(!view->cpu[DOTR_MONSTER_VIEWER_VERTEX].data && !view->cpu[DOTR_MONSTER_VIEWER_POLYGON].data);
    scene();
    CHECK(dotr_viewer_slot_close(&slot) == -EAGAIN && !released);
    packets(view->draw);
    CHECK(!dotr_viewer_slot_release(&slot, lease));
    CHECK(!dotr_viewer_slot_close(&slot));
    CHECK(!live && released == 4 && raw_freed == 2 && !slot.mesh);
    start();
    fail_mesh = 3; /* geometry cache allocation, after the index and mesh */
    CHECK(pump(0) == -ENOMEM && reads == 4 && !slot.mesh && !raw_freed);
    CHECK(dotr_viewer_slot_acquire(&slot, 7, &view, &lease) == -ENOMEM);
    CHECK(!dotr_viewer_slot_close(&slot) && !live && released == 4 && raw_freed == 2);
    start();
    held = 1;
    CHECK(pump(1) == -EAGAIN && reads == 1);
    CHECK(dotr_viewer_slot_poll(&slot, 8) == -ESTALE);
    CHECK(dotr_viewer_slot_close(&slot) == -EAGAIN && slot.direct.cancelled && !released);
    held = 0;
    CHECK(!dotr_viewer_slot_close(&slot) && released == 1);
    start();
    corrupt = 1;
    CHECK(pump(0) == -EBADMSG && reads == 1);
    CHECK(dotr_viewer_slot_acquire(&slot, 7, &view, &lease) == -EBADMSG);
    CHECK(!dotr_viewer_slot_close(&slot) && !live && released == 1);
#ifdef TEST_VIEWER_ROOM
    corrupt = 0;
    allocated = released = reads = cpu_checks = raw_freed = 0;
    CHECK(dotr_viewer_mode_begin(&mode,&room_owner,&slot,1,7,verify) == -ENOENT);
    CHECK(!reserved && !live && !callback);
    CHECK(!dotr_viewer_mode_begin(&mode,&room_owner,&slot,0,7,verify));
    CHECK(dotr_viewer_mode_poll(&mode,8) == -ESTALE && dotr_viewer_mode_poll(&mode,7) == -ESTALE);
    CHECK(!dotr_viewer_mode_close(&mode) && retired == 1);
    room_test();
    CHECK(!dotr_viewer_slot_close(&slot) && !live && released == 11);
    CHECK(!dotr_viewer_room_begin(&room_owner, 7, verify));
    CHECK(dotr_viewer_room_poll(&room_owner, 7) == -EAGAIN);
    held = 1;
    CHECK(dotr_viewer_room_close(&room_owner) == -EAGAIN);
    held = 0;
    CHECK(!dotr_viewer_room_close(&room_owner) && released == 12 && !live);
    CHECK(!dotr_viewer_room_begin(&room_owner, 7, verify));
    CHECK(room_pump(1) == -EAGAIN && callback);
    CHECK(dotr_viewer_room_close(&room_owner) == -EAGAIN && released == 12 && discard);
    CHECK(dotr_viewer_room_close(&room_owner) == -EAGAIN && released == 12);
    if(callback) {
        /* SzFile discards a late transfer even if the device finished it. */
        callback(context, 1, discard ? -ECANCELED : (int)pending);
        callback = NULL;
    }
    CHECK(!dotr_viewer_room_close(&room_owner) && released == 19 && !live);
    board_test();
#endif
done:
    viewer_result();
    return errors != 0;
}
