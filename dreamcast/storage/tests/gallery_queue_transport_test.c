/* Only the device/VFS boundary is simulated. Link the actual SzFile game
 * queue and /cd bridge with the Storage consumer under test. */
#include <dc/cdrom.h>
#include <dc/fs_iso9660.h>
#include <kos/fs.h>
#include <fcntl.h>
#include <string.h>

void test_failure(unsigned line);
void test_original_read(unsigned offset, void *destination, unsigned bytes);
#define CHECK(expr) do { if(!(expr)) test_failure(__LINE__ + 1000); } while(0)

#ifdef DOTR_MODEL_RANGE_TEST
#include "../model_range.h"
#include "model_ranges_fixture.h"
#define FIXTURE_PATH "/cd/MODEL/M000.BIN"
#define FIXTURE_BYTES model_package_bytes
#elif defined(DOTR_GALLERY_NATIVE_TEST)
#include "../gallery_window.h"
#define FIXTURE_PATH "/cd/DATA/PICTURE.VQ"
#define FIXTURE_BYTES DOTR_GALLERY_FILE_BYTES
#else
#define FIXTURE_PATH "/cd/DATA/PICTURE.MRG"
#define FIXTURE_BYTES 16054272
#endif
static unsigned open_fd, position, file_bytes = FIXTURE_BYTES;
static unsigned submits, cancels;
static struct {
    unsigned offset, bytes, active, ready, short_read, destroyable;
    void *destination;
} request;

file_t fs_open(const char *path, int mode) {
    CHECK(!open_fd && mode == O_RDONLY && !strcmp(path, FIXTURE_PATH));
    open_fd = 1;
    position = 0;
    return 32;
}
int fs_close(file_t fd) {
    CHECK(fd == 32 && open_fd && !request.active);
    open_fd = 0;
    return 0;
}
ssize_t fs_total(file_t fd) { CHECK(fd == 32 && open_fd); return file_bytes; }
off_t fs_seek(file_t fd, off_t offset, int whence) {
    CHECK(fd == 32 && open_fd && !request.active && whence == SEEK_SET);
    CHECK(offset >= 0 && (unsigned)offset < file_bytes && !(offset & 2047));
    position = (unsigned)offset;
    return offset;
}

cdrom_request_t *fs_iso9660_read_direct_async(file_t fd, void *buffer, size_t sectors, uint32_t timeout,
        cdrom_request_callback_t callback, void *context) {
    CHECK(sectors && sectors <= file_bytes / 2048);
    size_t bytes = sectors * 2048;
    CHECK(fd == 32 && open_fd && !request.active && !timeout && !callback && !context);
    CHECK(!((uintptr_t)buffer & 31) && !(bytes & 2047) && bytes <= file_bytes - position);
#ifdef DOTR_MODEL_RANGE_TEST
    CHECK(bytes > 0 && bytes <= DOTR_MODEL_READ_BYTES && position < file_bytes);
#elif defined(DOTR_GALLERY_NATIVE_TEST)
    CHECK(bytes && !(bytes % DOTR_GALLERY_ROW_BYTES) && bytes <= DOTR_GALLERY_WINDOW_BYTES);
    CHECK(!(position % DOTR_GALLERY_ROW_BYTES) && position < file_bytes);
#else
    CHECK((submits == 0 && position == 800 * 0x4800u && bytes == 71 * 0x4800u) ||
          (submits != 0 && position == 864 * 0x4800u && bytes == 7 * 0x4800u));
#endif
    ++submits;
    request.offset = position;
    request.bytes = bytes;
    request.active = 1;
    request.ready = request.short_read = request.destroyable = 0;
    request.destination = buffer;
    return (cdrom_request_t *)&request;
}

/* All fixture reads are full sectors into aligned buffers. */
cdrom_request_t *fs_iso9660_read_async(file_t fd, void *buffer, size_t bytes, uint32_t timeout,
        cdrom_request_callback_t callback, void *context) {
    (void)fd; (void)buffer; (void)bytes; (void)timeout; (void)callback; (void)context;
    CHECK(0);
    return NULL;
}

int cdrom_request_get_status(const cdrom_request_t *read, cdrom_request_status_t *result) {
    CHECK(read == (cdrom_request_t *)&request && request.active);
    *result = (cdrom_request_status_t){
        .state = request.ready ? CDROM_REQUEST_COMPLETE : CDROM_REQUEST_RUNNING,
        .data_bytes = request.ready ? request.bytes - 2048 * request.short_read : 0,
    };
    return 0;
}
int cdrom_request_cancel(cdrom_request_t *read) {
    CHECK(read == (cdrom_request_t *)&request && request.active);
    ++cancels;
    return 0;
}
int cdrom_request_destroy(cdrom_request_t *read) {
    CHECK(read == (cdrom_request_t *)&request && request.active && request.ready);
    if(!request.destroyable)
        return -1;
    request.active = 0;
    return 0;
}

void test_complete(unsigned short_read) {
    CHECK(request.active && !request.ready);
    request.short_read = short_read;
    request.ready = 1;
    unsigned transferred = request.bytes - 2048 * short_read;
    if(transferred)
        test_original_read(request.offset, request.destination, transferred);
}
void test_allow_destroy(void) { CHECK(request.ready); request.destroyable = 1; }
void test_file_bytes(unsigned bytes) { CHECK(!open_fd); file_bytes = bytes; }
unsigned test_submits(void) { return submits; }
unsigned test_cancels(void) { return cancels; }
unsigned test_pending(void) { return request.active; }
unsigned test_descriptor_open(void) { return open_fd; }

#if defined(DOTR_MODEL_RANGE_TEST) || defined(DOTR_GALLERY_NATIVE_TEST)
void test_corrupt(unsigned position) {
    CHECK(request.active && request.ready && position < request.bytes);
    ((unsigned char *)request.destination)[position] ^= 1;
}
#endif
