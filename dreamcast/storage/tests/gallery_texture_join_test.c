#include "../gallery_texture_source.h"
#include "gallery_native_fixture.h"

#include <errno.h>
#include <string.h>

void SzFile_Init(void);
int32_t SzFile_DoRequestS(void);
void test_failure(unsigned line);
void test_original_read(unsigned offset, void *destination, unsigned bytes);
void test_complete(unsigned short_read);
void test_allow_destroy(void);
unsigned test_submits(void);
unsigned test_pending(void);
#define CHECK(expr) do { if(!(expr)) test_failure(__LINE__); } while(0)

static dotr_gallery_cache_t cache;
static dotr_gallery_queue_t queue = {.cache = &cache};
static dotr_picture_frame_t frame;
static unsigned uploads, fail_upload, began, frees;
static uint64_t scene;
static pvr_render_stage_t stage = PVR_RENDER_STAGE_QUEUED;
static uint8_t texture_memory[DOTR_PICTURE_SLOTS * DOTR_PICTURE_BYTES];
static uint8_t reference[DOTR_PICTURE_BYTES];
static const uintptr_t vram = PVR_RAM_INT_BASE + 0x10000u;

int *__errno(void) {
    static int error;
    return &error;
}

int hardware_sys_mode(int *region) {
    CHECK(region == NULL);
    return HW_TYPE_RETAIL;
}

pvr_ptr_t pvr_mem_malloc(size_t bytes) {
    CHECK(bytes == sizeof(texture_memory));
    return (pvr_ptr_t)vram;
}

void pvr_mem_free(pvr_ptr_t ptr) {
    CHECK((uintptr_t)ptr == vram);
    ++frees;
}

void pvr_txr_surface_release(pvr_txr_surface_t *surface) {
    CHECK(!surface->owns_vram);
    memset(surface, 0, sizeof(*surface));
}

int pvr_txr_surface_upload(const pvr_txr_surface_t *surface, const void *data,
                           size_t bytes, pvr_txr_transfer_t transfer) {
    CHECK(bytes == DOTR_PICTURE_BYTES && surface->byte_size == bytes);
    CHECK(transfer == PVR_TXR_TRANSFER_DMA && !((uintptr_t)data & 31u));
    CHECK(cache.slots[0].refs + cache.slots[1].refs == 1);
    if(fail_upload) {
        errno = EIO;
        return -1;
    }
    uintptr_t offset = (uintptr_t)surface->vram - vram;
    CHECK(offset <= sizeof(texture_memory) - bytes);
    memcpy(texture_memory + offset, data, bytes);
    ++uploads;
    return 0;
}

void pvr_scene_begin(void) { ++began; }

int pvr_scene_finish_tracked(pvr_render_ticket_t *ticket) {
    *ticket = (pvr_render_ticket_t){.id = ++scene};
    return 0;
}

int pvr_render_ticket_get_stage(const pvr_render_ticket_t *ticket, pvr_render_stage_t *result) {
    CHECK(ticket->id == scene);
    *result = stage;
    return 0;
}

static void fetch(unsigned row, dotr_picture_binding_t *binding) {
    CHECK(dotr_gallery_bind(&queue, &frame, row, binding) == -EAGAIN);
    CHECK(SzFile_DoRequestS() == 0 && test_pending());
    test_complete(0);
    CHECK(SzFile_DoRequestS() == 0 && test_pending());
    CHECK(dotr_gallery_bind(&queue, &frame, row, binding) == -EAGAIN);
    test_allow_destroy();
    CHECK(SzFile_DoRequestS() == 1 && !test_pending());
}

int gallery_texture_join_test(void) {
    SzFile_Init();
    CHECK(dotr_gallery_init_native_queued(&cache, DOTR_GALLERY_FILE_BYTES,
        gallery_native_crc32, DOTR_GALLERY_ROWS) == 0);
    CHECK(dotr_picture_open(&frame) == 0);
    const unsigned rows[] = {0, 672, 870};
    dotr_picture_binding_t bindings[3], hit;
    for(unsigned i = 0; i < 3; ++i) {
        fetch(rows[i], &bindings[i]);
        if(i == 0) {
            fail_upload = 1;
            CHECK(dotr_gallery_bind(&queue, &frame, rows[i], &bindings[i]) == -EIO);
            CHECK(!cache.slots[0].refs && !cache.slots[1].refs && !frame.count);
            fail_upload = 0;
        }
        CHECK(dotr_gallery_bind(&queue, &frame, rows[i], &bindings[i]) == 0);
        CHECK(!cache.slots[0].refs && !cache.slots[1].refs);
    }

    /* The third window displaced row 0 in CPU memory. Its GPU binding
     * still samples the original bytes without reopening the file. */
    dotr_gallery_row_t absent = {0};
    CHECK(dotr_gallery_acquire(&cache, 0, &absent) == -EAGAIN);
    CHECK(dotr_gallery_bind(&queue, &frame, 0, &hit) == 0);
    CHECK(test_submits() == 3 && uploads == 3 && hit.handle.generation == bindings[0].handle.generation);

    CHECK(dotr_picture_begin(&frame) == 0 && began == 1);
    for(unsigned i = 0; i < 3; ++i) {
        const pvr_txr_surface_t *surface = dotr_picture_surface(&frame, bindings[i]);
        CHECK(surface != NULL);
        test_original_read(rows[i] * DOTR_PICTURE_BYTES, reference, sizeof(reference));
        CHECK(!memcmp(texture_memory + ((uintptr_t)surface->vram - vram), reference, sizeof(reference)));
    }
    pvr_render_ticket_t ticket;
    CHECK(dotr_picture_finish(&frame, &ticket) == 0 && ticket.id == 1);
    CHECK(dotr_picture_retire(&frame) < 0 && errno == EAGAIN && frame.count == 3);
    CHECK(dotr_gallery_bind(&queue, &frame, 0, &hit) == -EBUSY);
    stage = PVR_RENDER_STAGE_COMPLETE;
    CHECK(dotr_picture_retire(&frame) == 0 && !frame.count);
    CHECK(dotr_picture_close(&frame) == 0 && frees == 1);
    CHECK(dotr_gallery_close(&cache) == 0);
    return 0;
}
