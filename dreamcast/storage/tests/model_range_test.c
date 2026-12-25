#include "../model_range.h"
#include "dreamcast/file_disc.h"
#include "model_ranges_fixture.h"
#include "sha256.h"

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

static const char manifest_path[] = "MODEL/M000.BIN";
static dotr_model_reader_t reader;
static _Alignas(32) uint8_t destination[238040 + 32];
static _Alignas(32) uint8_t alternative[DOTR_MODEL_SECTOR_BYTES];
static uint8_t reference[DOTR_MODEL_READ_BYTES];

static int verify(const void *data, size_t bytes, const uint8_t *expected) {
    dotr_ram_sha256_t hash;
    uint8_t actual[DOTR_MODEL_DIGEST_BYTES];
    CHECK(!test_pending() && !test_descriptor_open());
    dotr_ram_sha256_init(&hash);
    dotr_ram_sha256_update(&hash, data, bytes);
    dotr_ram_sha256_final(&hash, actual);
    return memcmp(actual, expected, sizeof(actual)) == 0;
}

static uint32_t begin(const dotr_model_extent_t *extent) {
    uint32_t generation;
    memset(destination, 0xc7, sizeof(destination));
    CHECK(dotr_model_begin(&reader, manifest_path, model_package_bytes, extent, destination,
                           extent->logical_bytes, verify, &generation) == 0);
    return generation;
}

static void activate(uint32_t generation) {
    CHECK(dotr_model_poll(&reader, generation) == -EAGAIN);
    CHECK(SzFile_DoRequestS() == 0 && test_pending());
}

static void retire(int success) {
    test_allow_destroy();
    CHECK(SzFile_DoRequestS() == success && !test_pending() && !test_descriptor_open());
}

static void blocked_callback(void *context, uint32_t ticket, int result) {
    CHECK(context == &reader && ticket && result == -ECANCELED);
    CHECK(!test_pending() && !test_descriptor_open());
}

static void compare(const dotr_model_extent_t *extent, const uint8_t *data) {
    for(unsigned offset = 0; offset < extent->logical_bytes; offset += sizeof(reference)) {
        unsigned bytes = extent->logical_bytes - offset;
        if(bytes > sizeof(reference))
            bytes = sizeof(reference);
        test_original_read(extent->offset + offset, reference, bytes);
        CHECK(!memcmp(reference, data + offset, bytes));
    }
    CHECK(destination[extent->logical_bytes] == 0xc7);
}

static void every_member(void) {
    for(unsigned i = 0; i < sizeof(model_members) / sizeof(model_members[0]); ++i) {
        const dotr_model_extent_t *extent = &model_members[i].extent;
        uint32_t generation = begin(extent);
        unsigned previous = test_submits();
        for(unsigned chunks = 0; chunks < 10; ++chunks) {
            int status = dotr_model_poll(&reader, generation);
            if(!status)
                break;
            CHECK(status == -EAGAIN && SzFile_DoRequestS() == 0 && test_pending());
            test_complete(0);
            retire(1);
        }
        const void *data;
        size_t bytes;
        CHECK(test_submits() - previous == (unsigned)(extent->logical_bytes >= 2048) +
                                           (unsigned)((extent->logical_bytes & 2047) != 0));
        CHECK(dotr_model_acquire(&reader, generation, &data, &bytes) == 0);
        CHECK(data == destination && bytes == extent->logical_bytes);
        compare(extent, data);
        CHECK(dotr_model_acquire(&reader, generation, &data, &bytes) == -EBUSY);
        CHECK(dotr_model_discard(&reader, generation) == -EBUSY);
        uint32_t other;
        CHECK(dotr_model_begin(&reader, manifest_path, model_package_bytes, extent, alternative,
                               sizeof(alternative), verify, &other) == -EBUSY);
        CHECK(dotr_model_release(&reader, generation) == 0);
        CHECK(dotr_model_poll(&reader, generation) == -EINVAL);
    }
}

static void direct_cancel(const dotr_model_extent_t *texture) {
    uint32_t generation = begin(texture);
    activate(generation);
    CHECK(dotr_model_cancel(&reader, generation) == 0);
    test_complete(0);
    const void *data;
    size_t bytes;
    CHECK(SzFile_DoRequestS() == 0 && dotr_model_discard(&reader, generation) == -EBUSY);
    CHECK(dotr_model_acquire(&reader, generation, &data, &bytes) == -EAGAIN);
    retire(0);
    CHECK(dotr_model_acquire(&reader, generation, &data, &bytes) == -ECANCELED);
    CHECK(dotr_model_discard(&reader, generation) == 0);
}

static void failure_and_retry(const dotr_model_extent_t *small) {
    uint32_t ticket;
    CHECK(dotr_file_read_exact_sectors(manifest_path, model_package_bytes, small->offset,
        alternative, sizeof(alternative), blocked_callback, &reader, &ticket) == 0);
    uint32_t current = begin(small);
    CHECK(dotr_model_poll(&reader, current) == -EAGAIN && !reader.file_ticket);
    CHECK(dotr_file_cancel_exact(ticket) == 0);
    CHECK(SzFile_DoRequestS() == 0 && !test_pending());
    activate(current);

    CHECK(dotr_model_cancel(&reader, current) == 0 && test_cancels() == 1);
    test_complete(0);
    CHECK(SzFile_DoRequestS() == 0 && test_pending() && test_descriptor_open());
    CHECK(dotr_model_discard(&reader, current) == -EBUSY);
    CHECK(dotr_model_poll(&reader, current) == -EAGAIN && destination[0] == 0xc7);
    retire(0);
    CHECK(dotr_model_poll(&reader, current) == -ECANCELED && destination[0] == 0xc7);
    CHECK(dotr_model_discard(&reader, current) == 0);

    uint32_t stale = current;
    current = begin(small);
    CHECK(stale != current && dotr_model_cancel(&reader, stale) == -EINVAL);
    CHECK(dotr_model_release(&reader, stale) == -EINVAL);
    activate(current);
    test_complete(0);
    test_corrupt(small->logical_bytes);
    retire(1);
    CHECK(dotr_model_poll(&reader, current) == -EBADMSG && destination[0] == 0xc7);
    CHECK(dotr_model_discard(&reader, current) == 0);

    current = begin(small);
    activate(current);
    test_complete(0);
    test_corrupt(0);
    retire(1);
    CHECK(dotr_model_poll(&reader, current) == -EBADMSG);
    CHECK(dotr_model_discard(&reader, current) == 0);

    current = begin(small);
    activate(current);
    test_complete(1);
    retire(0);
    CHECK(dotr_model_poll(&reader, current) == -EIO);
    CHECK(dotr_model_discard(&reader, current) == 0);

    test_file_bytes(model_package_bytes - DOTR_MODEL_SECTOR_BYTES);
    current = begin(small);
    CHECK(dotr_model_poll(&reader, current) == -EAGAIN);
    CHECK(SzFile_DoRequestS() == 0 && !test_pending() && !test_descriptor_open());
    CHECK(dotr_model_poll(&reader, current) == -EIO);
    CHECK(dotr_model_discard(&reader, current) == 0);
    test_file_bytes(model_package_bytes);

    current = begin(small);
    activate(current);
    test_complete(0);
    retire(1);
    const void *data;
    size_t bytes;
    CHECK(dotr_model_poll(&reader, current) == 0);
    CHECK(dotr_model_acquire(&reader, current, &data, &bytes) == 0);
    compare(small, data);
    CHECK(dotr_model_release(&reader, current) == 0);
}

int model_range_test(void) {
    SzFile_Init();
    const dotr_model_extent_t *small = &model_members[7].extent;
    CHECK(small->logical_bytes == 48);
    uint32_t sentinel = 917;
    dotr_model_extent_t bad = *small;
    bad.offset = model_package_bytes;
    CHECK(dotr_model_begin(&reader, manifest_path, model_package_bytes, &bad, destination,
                           sizeof(destination), verify, &sentinel) == -EINVAL);
    CHECK(dotr_model_begin(&reader, manifest_path, model_package_bytes, small, destination,
                           47, verify, &sentinel) == -ENOSPC);
    CHECK(dotr_model_begin(&reader, manifest_path, model_package_bytes, small, destination + 1,
                           sizeof(destination) - 1, verify, &sentinel) == -EINVAL);
    CHECK(dotr_model_begin(&reader, manifest_path, model_package_bytes, small, &reader,
                           sizeof(reader), verify, &sentinel) == -EINVAL);
    CHECK(sentinel == 917 && !test_submits());
    failure_and_retry(small);
    direct_cancel(&model_members[0].extent);
    every_member();
    return 0;
}
