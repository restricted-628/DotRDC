/* Real libAFS, SHA, CPU queue owner and PVR layout. Controlled I/O and VRAM. */
#include "viewer_slot.h"
#include "dreamcast/data_afs.h"
#include "dreamcast/file_disc.h"
#include "sha256.h"
#include "samples.inc"
#include <errno.h>
#include <string.h>

extern const unsigned char samples[];
static volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static _Alignas(32) unsigned char pool[400*1024], textures[4][65536];
static unsigned cursor, live, allocated, released, reads, pending, corrupt, held, cpu_checks;
static dotr_viewer_slot_t slot;
static dotr_file_exact_complete_t callback;
static void *context;

void *__wrap_aligned_alloc(size_t align, size_t size) {
    unsigned next = cursor + ((size + 31) & ~31u);
    CHECK(align == 32 && next <= sizeof(pool));
    if(next > sizeof(pool)) return NULL;
    void *p = pool + cursor;
    cursor = next;
    ++live;
    return p;
}
void *__wrap_malloc(size_t size) { return __wrap_aligned_alloc(32, size); }
void __wrap_free(void *p) {
    if(p) {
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
    allocated = released = reads = cpu_checks = 0;
    CHECK(!dotr_viewer_slot_begin(&slot, 0, 0, 7, verify));
}
__attribute__((noinline)) void viewer_result(void) { __asm__ volatile(""); }
int main(void) {
    const dotr_viewer_assets_t *view;
    uint32_t lease;
    CHECK(!dotr_data_afs_mount());
    CHECK(dotr_viewer_slot_begin(&slot, 0, 1, 7, verify) == -ENOENT);
    start();
    CHECK(!pump(0));
    CHECK(cpu_checks == 7 && reads == 4 && allocated == 4 && !released);
    CHECK(dotr_viewer_slot_begin(&slot, 0, 0, 7, verify) == DOTR_VIEWER_WARM);
    CHECK(!dotr_viewer_slot_acquire(&slot, 7, &view, &lease));
    CHECK(view && view->node_count == 131 && view->idle_tracks && view->node_bounds);
    CHECK(dotr_viewer_slot_close(&slot) == -EAGAIN && !released);
    CHECK(!dotr_viewer_slot_release(&slot, lease));
    CHECK(!dotr_viewer_slot_close(&slot));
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
    viewer_result();
    return errors != 0;
}
