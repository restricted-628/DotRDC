#include "common.h"
#include "../gallery_queue.h"
#include "dreamcast/file_disc.h"

#define __errno dotr_newlib_errno_declaration
#include <errno.h>
#undef __errno

void test_failure(unsigned line);
void test_original_read(unsigned offset, void *destination, unsigned bytes);
void test_complete(unsigned short_read);
void test_allow_destroy(void);
void test_file_bytes(unsigned bytes);
unsigned test_submits(void);
unsigned test_cancels(void);
unsigned test_pending(void);
unsigned test_descriptor_open(void);
#define CHECK(expr) do { if(!(expr)) test_failure(__LINE__); } while(0)

static dotr_gallery_cache_t cache;
static dotr_gallery_queue_t queue = { .cache = &cache };
static _Alignas(32) unsigned char old_tail[71 * DOTR_GALLERY_ROW_BYTES];
static unsigned char reference[DOTR_GALLERY_ROW_BYTES];
static char filename[64];
static unsigned legacy_done, legacy_ok;

const struct dotr_disc_file dotr_disc_files[97] = {
    {"DATA/PICTURE.MRG", 9377, 7839}
};

s8 *RhMem_FillMemory(s8 *dst, s8 value, s32 size) {
    for(s32 i = 0; i < size; ++i)
        dst[i] = value;
    return dst;
}
s32 SzMem_Alloc(s32 size) { (void)size; CHECK(0); return 0; }
void *memalign(unsigned alignment, unsigned size) {
    (void)alignment; (void)size; CHECK(0); return NULL; /* all destinations supplied */
}
char *SzMem_StrDup(char *src) {
    CHECK(!filename[0]);
    s32 bytes = __builtin_strlen(src) + 1;
    CHECK(bytes <= (s32)sizeof(filename));
    return __builtin_memcpy(filename, src, bytes);
}
void SzMem_Free(s32 ptr) { CHECK(ptr == (s32)filename); filename[0] = 0; }
char *func_0019BDD8(char *dst, const char *src) { return __builtin_strcpy(dst, src); }
s32 func_0019BEF0(const char *s) { return __builtin_strlen(s); }
char *func_0019C478(const char *s, s32 ch) { return __builtin_strrchr(s, ch); }
s32 SzDuel_Xax2New(s32 number) { (void)number; CHECK(0); return -1; }
int strncasecmp(const char *a, const char *b, u32 n) {
    for(u32 i = 0; i < n; ++i) {
        int ac = a[i] >= 'a' && a[i] <= 'z' ? a[i] - 32 : a[i];
        int bc = b[i] >= 'a' && b[i] <= 'z' ? b[i] - 32 : b[i];
        if(ac != bc || !ac)
            return ac - bc;
    }
    return 0;
}

static void legacy_cb(void *request, s32 ok) {
    CHECK(request != NULL && !test_pending() && !test_descriptor_open());
    legacy_done++;
    legacy_ok = ok;
}

static void forbidden_callback(void *context, uint32_t ticket, int result) {
    (void)context;
    (void)ticket;
    (void)result;
    CHECK(0);
}

static void exact_bad_span(void) {
    uint32_t marker = 123;
    CHECK(dotr_file_read_exact_sectors("DATA/PICTURE.MRG", DOTR_GALLERY_FILE_BYTES,
        DOTR_GALLERY_FILE_BYTES, cache.data[0], 2048,
        forbidden_callback, NULL, &marker) == -EINVAL);
    CHECK(dotr_file_read_exact_sectors("DATA/PICTURE.MRG", DOTR_GALLERY_FILE_BYTES,
        0, cache.data[0] + 1, 2048, forbidden_callback, NULL, &marker) == -EINVAL);
    CHECK(dotr_file_read_exact_sectors("DATA/PICTURE.MRG", DOTR_GALLERY_FILE_BYTES,
        1, cache.data[0], 2048, forbidden_callback, NULL, &marker) == -EINVAL);
    CHECK(marker == 123 && !SzFile_InqRequest(-1) && !test_submits());
}

static void compare_row(unsigned row, const dotr_gallery_row_t *view) {
    unsigned offset = row * DOTR_GALLERY_ROW_BYTES;
    test_original_read(offset, reference, sizeof(reference));
    CHECK(!__builtin_memcmp(reference, view->data, sizeof(reference)));
    CHECK(view->row_bytes == DOTR_GALLERY_ROW_BYTES);
}

int gallery_queue_test(void) {
    SzFile_Init();
    CHECK(dotr_gallery_init_queued(&cache, DOTR_GALLERY_FILE_BYTES) == 0);
    exact_bad_span();

    CHECK(dotr_gallery_queue_request(&queue, 870) == 0);
    uint32_t cancelled = queue.file_ticket;
    CHECK(dotr_gallery_queue_cancel(&queue) == 0 && SzFile_InqRequest(-1));
    CHECK(SzFile_DoRequestS() == 0 && !test_submits() && !SzFile_InqRequest(-1));
    CHECK(dotr_gallery_queue_status(&queue) == -ECANCELED);

    CHECK(SzFile_ReadRequestParam(0x1000, 0, (s32)"DATA/PICTURE.MRG", (s32)old_tail,
        sizeof(old_tail), 800 * DOTR_GALLERY_ROW_BYTES, sizeof(old_tail),
        (s32)legacy_cb, 0) != 0);
    CHECK(SzFile_DoRequestS() == 0 && test_submits() == 1);
    test_complete(0);
    test_allow_destroy();
    CHECK(SzFile_DoRequestS() == 1 && legacy_done == 1 && legacy_ok == 1);

    CHECK(dotr_gallery_queue_request(&queue, 870) == 0);
    CHECK(dotr_file_cancel_exact(cancelled) == -EINVAL);
    CHECK(SzFile_DoRequestS() == 0 && test_submits() == 2 && test_descriptor_open());
    CHECK(dotr_gallery_queue_cancel(&queue) == 0 && test_cancels() == 1);
    CHECK(SzFile_DoRequestS() == 0 && test_pending());
    test_complete(0);  /* A late complete response still carries valid bytes. */
    CHECK(SzFile_DoRequestS() == 0 && test_pending() && test_descriptor_open());
    CHECK(dotr_gallery_queue_status(&queue) == -EAGAIN);
    CHECK(dotr_gallery_close(&cache) == -EBUSY);
    CHECK(dotr_gallery_queue_request(&queue, 0) == -EBUSY);
    test_allow_destroy();
    CHECK(SzFile_DoRequestS() == 0 && !test_pending() && !test_descriptor_open());
    CHECK(dotr_gallery_queue_status(&queue) == -ECANCELED);
    dotr_gallery_row_t view = {0};
    CHECK(dotr_gallery_acquire(&cache, 870, &view) == -EAGAIN && !view.data);

    test_file_bytes(DOTR_GALLERY_FILE_BYTES - 2048);
    CHECK(dotr_gallery_queue_request(&queue, 864) == 0);
    CHECK(SzFile_DoRequestS() == 0 && !test_pending() && !test_descriptor_open());
    CHECK(dotr_gallery_queue_status(&queue) == -EIO && test_submits() == 2);
    test_file_bytes(DOTR_GALLERY_FILE_BYTES);

    CHECK(dotr_gallery_queue_request(&queue, 870) == 0);
    CHECK(SzFile_DoRequestS() == 0 && test_submits() == 3);
    test_complete(1);
    test_allow_destroy();
    CHECK(SzFile_DoRequestS() == 0 && dotr_gallery_queue_status(&queue) == -EIO);
    CHECK(dotr_gallery_acquire(&cache, 870, &view) == -EAGAIN && !view.data);

    CHECK(dotr_gallery_queue_request(&queue, 870) == 0);
    CHECK(SzFile_DoRequestS() == 0 && test_submits() == 4);
    test_complete(0);
    CHECK(SzFile_DoRequestS() == 0 && dotr_gallery_queue_status(&queue) == -EAGAIN);
    test_allow_destroy();
    CHECK(SzFile_DoRequestS() == 1 && dotr_gallery_queue_status(&queue) == 0);
    for(unsigned row = 864; row <= 870; ++row) {
        CHECK(!dotr_gallery_acquire(&cache, row, &view));
        compare_row(row, &view);
        CHECK(!__builtin_memcmp(view.data, old_tail + (row - 800) * DOTR_GALLERY_ROW_BYTES,
                                DOTR_GALLERY_ROW_BYTES));
        CHECK(!dotr_gallery_release(&cache, view.ticket));
    }
    CHECK(dotr_gallery_queue_request(&queue, 870) == 1 && test_submits() == 4);
    CHECK(!dotr_gallery_close(&cache) && !SzFile_InqRequest(-1));
    return 0;
}
