/* Real libAFS, SHA, CPU queue owner and PVR layout. Controlled I/O and VRAM. */
#include "viewer_slot.h"
#include "dreamcast/data_afs.h"
#include "dreamcast/file_disc.h"
#include "sha256.h"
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
static void *context;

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
    CHECK(bytes == 65536 && allocated < 4);
    return (pvr_ptr_t)(0xa4010000u + 65536 * allocated++);
}
void pvr_mem_free(pvr_ptr_t p) {
    CHECK(p && !slot.direct.request && !held);
    ++released;
}
static int verify(const void *p, size_t size, const uint8_t *digest) {
    ovl_sha256_t h;
    uint8_t actual[32];
    ovl_sha256_init(&h);
    ovl_sha256_update(&h, p, size);
    ovl_sha256_final(&h, actual);
    ++cpu_checks;
    return !memcmp(actual, digest, 32);
}
int dotr_disc_read_prefix(const char *path, unsigned bytes, void *p, unsigned n) {
    CHECK(!strcmp(path, "DATA/MONSTER.AFS") && bytes == 484638720 && n == slices[0].bytes);
    memcpy(p, samples, n);
    return 1;
}
int dotr_file_read_exact_sectors(const char *path, unsigned size, unsigned off, void *dst,
        unsigned bytes, dotr_file_exact_complete_t cb, void *ctx, uint32_t *ticket) {
    CHECK(!callback && !strcmp(path, "DATA/MONSTER.AFS") && size == 484638720);
    CHECK(slot.member < DOTR_VIEWER_CPU_MEMBERS);
    const struct slice *s = slices + 1 + slot.member;
    if(off < s->off || bytes > s->bytes || off - s->off > s->bytes - bytes) return -EINVAL;
    memcpy(dst, samples + s->pos + (off - s->off), bytes);
    callback = cb;
    context = ctx;
    pending = bytes;
    *ticket = 1;
    return 0;
}
int dotr_file_cancel_exact(uint32_t ticket) { CHECK(ticket == 1); return 0; }
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t size,
        size_t off, void *dst, size_t bytes, size_t capacity) {
    CHECK(!r->request && !callback && !slot.destination && !slot.read_generation);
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
int __wrap_dotr_practice_model_capture(dotr_practice_model_state_t *out,
        const dotr_practice_model_draw_t *model, const dotr_practice_draw_view_t *view,
        dotr_practice_model_work_t *work) {
    static const unsigned order[] = {38, 36, 37, 34, 35, 29};
    CHECK(view && work && prepared < 6 && model->asset->slot == order[prepared]);
    ++prepared;
    *out = (dotr_practice_model_state_t){.model=model};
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
    }
    op->bytes += 32;
    return placements == refuse ? -ENOSPC : 0;
}

static void scene(void) {
    static dotr_practice_model_asset_t assets[5];
    static dotr_practice_model_draw_t models[5];
    static dotr_practice_draw_view_t view;
    static dotr_practice_model_work_t work;
    static _Alignas(32) unsigned char buffers[2][8192];
    dotr_viewer_frame_t frame = {.opaque={buffers[0], 8192, 32}, .cutout={buffers[1], 8192, 0}};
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
#ifdef DOTR_COMPACT_JOINT_SPANS
    CHECK(view->draw->packed->topology.runs && view->draw->packed->topology.run_count);
#else
    CHECK(!view->draw->packed->topology.runs);
#endif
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
done:
    viewer_result();
    return errors != 0;
}
