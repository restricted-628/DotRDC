/* Real picture reader, CRC, KOS surface layout, residency and reservation.
 * Only the VRAM aperture, GD request and device endpoints are simulated. */
#include "gallery_texture.h"
#include "gallery_window.h"
#include "practice_gallery_crc.inc"
#include <errno.h>
#include <string.h>

extern const uint8_t rows[][DOTR_PICTURE_BYTES];
static const unsigned ids[] = {0, 99, 100, 870};
static const uintptr_t base = PVR_RAM_INT_BASE + 0x10000u;
static _Alignas(32) uint8_t memory[4 * DOTR_PICTURE_BYTES];
static dotr_picture_frame_t frame;
static unsigned reads, stalled, corrupt, released;
volatile unsigned first, failures, checks;
static int transport;
#define CHECK(v) do { ++checks; if(!(v)) { if(!failures++) first = __LINE__; } } while(0)

int *__errno(void) { static int e; return &e; }
int hardware_sys_mode(int *region) { CHECK(!region); return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t bytes) { CHECK(bytes == sizeof(memory)); return (pvr_ptr_t)base; }
void pvr_mem_free(pvr_ptr_t ptr) { CHECK((uintptr_t)ptr == base && !frame.read.request); ++released; }
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(!s->owns_vram);
    memset(s, 0, sizeof(*s));
}

int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t file_bytes,
                               size_t offset, void *dest, size_t bytes, size_t capacity) {
    CHECK(!strcmp(path, "/cd/DATA/PICTURE.VQ") && file_bytes == DOTR_GALLERY_FILE_BYTES);
    CHECK(bytes == DOTR_PICTURE_BYTES && capacity == bytes && !r->request);
    unsigned slot = frame.pending.handle.slot;
    CHECK(slot < 4 && frame.slots[slot].state == PVR_TXR_RESIDENCY_LOADING);
    CHECK((uintptr_t)dest == base + slot * DOTR_PICTURE_BYTES);
    if(transport) return transport;
    unsigned i = 0;
    while(i < 4 && offset != ids[i] * DOTR_PICTURE_BYTES) ++i;
    CHECK(i < 4);
    if(i == 4) return -EINVAL;
    *r = (dotr_vram_read_t){.request=(void *)rows[i], .bytes=bytes,
                            .destination=memory + ((uintptr_t)dest - base)};
    ++reads;
    return 0;
}

void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(!verify && r->request && frame.slots[frame.pending.handle.slot].pin_count == 1);
    if(stalled) return -EAGAIN;
    memcpy(r->destination, r->request, r->bytes);
    if(corrupt) ((uint8_t *)r->destination)[r->bytes - 1] ^= 1;
    int rc = r->cancelled ? -ECANCELED : transport;
    *r = (dotr_vram_read_t){0};
    return rc;
}

__attribute__((noinline,used)) void vq_result(void) { __asm__ volatile(""); }
int main(void) {
    dotr_picture_binding_t pin[4], hit;
    CHECK(!dotr_picture_open_count(&frame, 4));
    CHECK(dotr_picture_read(&frame, 871, gallery_native_crc32, &hit) == -EINVAL);
    transport = -EBUSY;
    CHECK(dotr_picture_read(&frame, 0, gallery_native_crc32, &hit) == -EAGAIN && !frame.read.request);
    transport = -ENOTSUP;
    CHECK(dotr_picture_read(&frame, 0, gallery_native_crc32, &hit) == -ENOTSUP && !frame.count);
    transport = 0;
    CHECK(dotr_picture_read(&frame, 0, gallery_native_crc32, &hit) == -EAGAIN);
    transport = -EIO;
    CHECK(dotr_picture_read(&frame, 0, gallery_native_crc32, &hit) == -EIO && !frame.count);
    transport = 0;
    corrupt = 1;
    CHECK(dotr_picture_read(&frame, 0, gallery_native_crc32, &hit) == -EAGAIN);
    CHECK(dotr_picture_read(&frame, 0, gallery_native_crc32, &hit) == -EBADMSG && !frame.count);
    corrupt = 0;
    for(unsigned i = 0; i < 4; ++i) {
        CHECK(dotr_picture_read(&frame, ids[i], gallery_native_crc32, &pin[i]) == -EAGAIN);
        CHECK(dotr_picture_read(&frame, ids[(i+1)%4], gallery_native_crc32, &hit) == -EBUSY);
        stalled = 1;
        CHECK(dotr_picture_read(&frame, ids[i], gallery_native_crc32, &pin[i]) == -EAGAIN);
        CHECK(dotr_picture_discard(&frame) < 0 && errno == EBUSY && frame.count == i);
        stalled = 0;
        CHECK(!dotr_picture_read(&frame, ids[i], gallery_native_crc32, &pin[i]));
        CHECK(!dotr_picture_read(&frame, ids[i], gallery_native_crc32, &hit));
        CHECK(hit.handle.generation == pin[i].handle.generation && frame.count == i + 1);
    }
    CHECK(reads == 6 && dotr_picture_read(&frame, 101, gallery_native_crc32, &hit) == -EBUSY);
    for(unsigned i = 0; i < 4; ++i) {
        const pvr_txr_surface_t *s = dotr_picture_prepared(&frame, pin[i]);
        CHECK(s && !memcmp(memory + ((uintptr_t)s->vram - base), rows[i], DOTR_PICTURE_BYTES));
    }
    CHECK(!dotr_picture_discard(&frame) && !frame.count);
    CHECK(!dotr_picture_read(&frame, 870, gallery_native_crc32, &hit) && reads == 6);
    CHECK(!dotr_picture_discard(&frame) && !dotr_picture_close(&frame));
    CHECK(!dotr_picture_open_count(&frame, 4));
    CHECK(dotr_picture_read(&frame, 100, gallery_native_crc32, &hit) == -EAGAIN);
    stalled = 1;
    CHECK(dotr_picture_cancel(&frame) == -EAGAIN && frame.read.cancelled);
    CHECK(dotr_picture_close(&frame) < 0 && errno == EBUSY && released == 1);
    stalled = 0;
    CHECK(!dotr_picture_cancel(&frame) && !frame.count && !frame.read.request);
    CHECK(!dotr_picture_close(&frame) && released == 2);
    vq_result();
    return !!failures;
}
