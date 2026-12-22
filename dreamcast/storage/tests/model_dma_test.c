/* From repo root: cc -std=c11 -Iinclude dreamcast/storage/{model_range.c,tests/model_dma_test.c} */
#include "../model_range.h"
#include "dreamcast/file_disc.h"
#include <assert.h>
#include <errno.h>
#include <string.h>

enum { sector = DOTR_MODEL_SECTOR_BYTES, span = 128 * sector, payload = span - 71 };
static _Alignas(32) unsigned char dst[span + 32], other[64];
static dotr_model_reader_t a, b;
static void *buffer, *context;
static dotr_file_exact_complete_t done;
static unsigned issued, length, offset, checks;

int dotr_file_read_exact_sectors(const char *path, unsigned size, unsigned off,
        void *out, unsigned n, dotr_file_exact_complete_t cb, void *ctx, uint32_t *ticket) {
    if(done) return -EBUSY;
    assert(path && size == span && off + n <= size);
    assert(n && !((off | n) % sector) && !((uintptr_t)out % 32));
    *ticket = ++issued;
    buffer = out; length = n; offset = off; done = cb; context = ctx;
    return 0;
}

int dotr_file_cancel_exact(uint32_t ticket) {
    assert(done && ticket == issued);
    return 0;
}

static void finish(int result) {
    dotr_file_exact_complete_t cb = done;
    done = NULL;
    cb(context, issued, result);
}

static int verify(const void *data, size_t n, const uint8_t expected[32]) {
    assert(!done && n == payload);
    const unsigned char *p = data;
    for(size_t i = 0; i < n; ++i) assert(p[i] == expected[0]);
    ++checks;
    return 1;
}

int main(void) {
    const dotr_model_extent_t large = {0, payload, span, {5}};
    const dotr_model_extent_t small = {0, 48, sector, {9}};
    uint32_t ga, gb;
    memset(dst, 0xa5, sizeof(dst));
    for(unsigned trial = 0; trial < 3; ++trial) {
        assert(!dotr_model_begin(&a, "a", span, &large, dst, span, verify, &ga));
        assert(dotr_model_poll(&a, ga) == -EAGAIN && buffer == dst && length == span);
        memset(dst, 5, payload);
        memset(dst + payload, trial == 0, span - payload);
        finish(trial == 1 ? span - sector : span);
        int rc = dotr_model_poll(&a, ga);
        assert(rc == (trial == 0 ? -EBADMSG : trial == 1 ? -EIO : 0));
        assert(!dotr_model_discard(&a, ga) && dst[span] == 0xa5);
    }
    assert(issued == 3 && checks == 1);
    memset(dst, 0xa5, sizeof(dst));
    assert(!dotr_model_begin(&a, "a", span, &large, dst, payload, verify, &ga));
    assert(!dotr_model_begin(&b, "b", span, &small, other, sizeof(other), verify, &gb));
    assert(dotr_model_poll(&a, ga) == -EAGAIN && length == span - sector && buffer == dst);
    memset(buffer, 5, length);
    finish(length);
    assert(dotr_model_poll(&a, ga) == -EAGAIN && length == sector && offset == span - sector);
    void *tail = buffer;
    memset(tail, 0, sector);
    memset(tail, 5, payload - offset);
    assert(dotr_model_poll(&b, gb) == -EAGAIN && !b.file_ticket);
    finish(sector);
    assert(!dotr_model_poll(&a, ga) && dst[payload] == 0xa5 && checks == 2);
    assert(dotr_model_poll(&b, gb) == -EAGAIN && buffer == tail);
    assert(!dotr_model_cancel(&b, gb) && dotr_model_discard(&b, gb) == -EBUSY);
    finish(-ECANCELED);
    assert(dotr_model_poll(&b, gb) == -ECANCELED && !dotr_model_discard(&b, gb));
    assert(!dotr_model_discard(&a, ga) && checks == 2);
}
