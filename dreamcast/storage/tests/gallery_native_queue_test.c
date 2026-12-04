#include "../gallery_queue.h"
#include "gallery_native_fixture.h"

#include <errno.h>
#include <string.h>

void SzFile_Init(void);
int32_t SzFile_DoRequestS(void);
void test_failure(unsigned line);
void test_original_read(unsigned offset, void *destination, unsigned bytes);
void test_complete(unsigned short_read);
void test_allow_destroy(void);
void test_corrupt(unsigned position);
void test_file_bytes(unsigned bytes);
unsigned test_submits(void);
unsigned test_cancels(void);
unsigned test_pending(void);
unsigned test_descriptor_open(void);
#define CHECK(expr) do { if(!(expr)) test_failure(__LINE__); } while(0)

static dotr_gallery_cache_t cache;
static dotr_gallery_queue_t queue = {.cache = &cache};
static uint8_t reference[DOTR_GALLERY_ROW_BYTES];

static void acquire(unsigned row, dotr_gallery_row_t *view) {
    CHECK(dotr_gallery_queue_get_native(&queue, row, view) == 0);
    test_original_read(row * DOTR_GALLERY_ROW_BYTES, reference, sizeof(reference));
    CHECK(view->row_bytes == sizeof(reference) && !memcmp(reference, view->data, sizeof(reference)));
}

static void start(unsigned row) {
    dotr_gallery_row_t absent = {0};
    CHECK(dotr_gallery_queue_get_native(&queue, row, &absent) == -EAGAIN);
    CHECK(!absent.data && SzFile_DoRequestS() == 0 && test_pending());
}

static void retire(int success) {
    test_allow_destroy();
    CHECK(SzFile_DoRequestS() == success && !test_pending() && !test_descriptor_open());
}

int gallery_native_queue_test(void) {
    SzFile_Init();
    CHECK(dotr_gallery_init_native_queued(&cache, DOTR_GALLERY_FILE_BYTES,
        gallery_native_crc32, DOTR_GALLERY_ROWS) == 0);
    dotr_gallery_row_t hold, peer, view = {0};
    start(0);
    CHECK(dotr_gallery_init_native_queued(&cache, DOTR_GALLERY_FILE_BYTES,
        gallery_native_crc32, DOTR_GALLERY_ROWS) == -EBUSY);
    test_complete(0);
    retire(1);
    acquire(0, &hold);

    start(870);
    acquire(1, &view);
    CHECK(dotr_gallery_release(&cache, view.ticket) == 0);
    test_complete(0);
    CHECK(SzFile_DoRequestS() == 0 && test_pending());
    CHECK(dotr_gallery_queue_get_native(&queue, 870, &peer) == -EAGAIN);
    retire(1);
    acquire(870, &peer);
    CHECK(dotr_gallery_queue_request(&queue, 100) == -EBUSY);
    CHECK(dotr_gallery_release(&cache, peer.ticket) == 0);
    CHECK(dotr_gallery_release(&cache, view.ticket) == -EINVAL);

    start(870 - 9);
    CHECK(dotr_gallery_queue_cancel(&queue) == 0 && test_cancels() == 1);
    test_complete(0);
    CHECK(SzFile_DoRequestS() == 0 && test_pending() && test_descriptor_open());
    CHECK(dotr_gallery_queue_status(&queue) == -EAGAIN);
    CHECK(dotr_gallery_close(&cache) == -EBUSY);
    retire(0);
    CHECK(dotr_gallery_queue_status(&queue) == -ECANCELED);

    start(87);
    test_complete(0);
    test_corrupt(7 * DOTR_GALLERY_ROW_BYTES + 2048);
    retire(1);
    acquire(80, &peer);
    CHECK(dotr_gallery_queue_get_native(&queue, 87, &view) == -EBADMSG);
    CHECK(dotr_gallery_queue_request(&queue, 87) == -EBUSY);
    CHECK(dotr_gallery_release(&cache, peer.ticket) == 0);
    start(87);
    test_complete(1);
    retire(0);
    CHECK(dotr_gallery_queue_status(&queue) == -EIO);

    test_file_bytes(DOTR_GALLERY_FILE_BYTES - DOTR_GALLERY_SECTOR_BYTES);
    CHECK(dotr_gallery_queue_request(&queue, 87) == 0);
    CHECK(SzFile_DoRequestS() == 0 && !test_descriptor_open() && !test_pending());
    CHECK(dotr_gallery_queue_status(&queue) == -EIO);
    test_file_bytes(DOTR_GALLERY_FILE_BYTES);
    start(87);
    test_complete(0);
    retire(1);
    acquire(87, &view);
    CHECK(dotr_gallery_release(&cache, view.ticket) == 0);
    acquire(0, &view);
    CHECK(dotr_gallery_release(&cache, view.ticket) == 0);
    CHECK(dotr_gallery_release(&cache, hold.ticket) == 0);
    CHECK(dotr_gallery_close(&cache) == 0);
    CHECK(test_submits() == 6);

    CHECK(dotr_gallery_init_native_queued(&cache, DOTR_GALLERY_FILE_BYTES,
        gallery_native_crc32, DOTR_GALLERY_ROWS) == 0);
    start(0);
    test_complete(0);
    retire(1);
    acquire(0, &view);
    CHECK(dotr_gallery_release(&cache, hold.ticket) == -EINVAL);
    CHECK(dotr_gallery_close(&cache) == -EBUSY);
    CHECK(dotr_gallery_release(&cache, view.ticket) == 0);
    CHECK(dotr_gallery_close(&cache) == 0);
    return 0;
}
