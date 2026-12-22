#include "../gallery_window.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static dotr_gallery_cache_t cache;
static unsigned char original_row[DOTR_GALLERY_ROW_BYTES];

enum fault { GOOD, SHORT_READ, CORRUPT_FINAL_ROW, IO_ERROR };
typedef struct {
    FILE *iso;
    long base;
    unsigned calls, bytes, widest;
    uint32_t last_offset;
    size_t last_bytes;
    uint32_t visible_ticket;
    unsigned visible_row, pending_checks;
    enum fault fault;
} source_t;

static int read_range(void *opaque, uint32_t offset, void *dst, size_t bytes) {
    source_t *source = opaque;
    assert(cache.loading && dotr_gallery_close(&cache) == -EBUSY);
    assert(!(offset % DOTR_GALLERY_SECTOR_BYTES));
    assert(!(bytes % DOTR_GALLERY_SECTOR_BYTES));
    assert(!((uintptr_t)dst % 32));
    assert(bytes && bytes <= DOTR_GALLERY_WINDOW_BYTES);
    assert(offset <= DOTR_GALLERY_FILE_BYTES && bytes <= DOTR_GALLERY_FILE_BYTES - offset);
    unsigned first = offset / DOTR_GALLERY_ROW_BYTES;
    unsigned last = first + bytes / DOTR_GALLERY_ROW_BYTES - 1;
    assert(first / 100 == last / 100);
    source->calls++;
    source->last_offset = offset;
    source->last_bytes = bytes;
    source->bytes += bytes;
    if(source->widest < bytes)
        source->widest = bytes;

    if(source->fault == IO_ERROR)
        return -EIO;
    assert(!fseek(source->iso, source->base + offset, SEEK_SET));
    size_t length = source->fault == SHORT_READ ? bytes - 1 : bytes;
    size_t got = fread(dst, 1, length, source->iso);
    if(source->visible_ticket) {
        dotr_gallery_row_t unpublished = {0};
        assert(dotr_gallery_acquire(&cache, first, &unpublished) == -EBUSY);
        assert(!unpublished.ticket && !unpublished.data);
        assert(dotr_gallery_evict(&cache, source->visible_row) == -EBUSY);
        assert(dotr_gallery_release(&cache, source->visible_ticket) == -EBUSY);
        ++source->pending_checks;
    }
    if(source->fault == CORRUPT_FINAL_ROW)
        ((unsigned char *)dst)[bytes - DOTR_GALLERY_ROW_BYTES] ^= 1;
    return (int)got;
}

static dotr_gallery_row_t acquire(unsigned row) {
    dotr_gallery_row_t view;
    assert(!dotr_gallery_acquire(&cache, row, &view));
    assert(view.data && view.row_bytes == DOTR_GALLERY_ROW_BYTES && view.ticket);
    return view;
}

static void compare_row(FILE *iso, long base, unsigned row, const dotr_gallery_row_t *view) {
    assert(!fseek(iso, base + row * DOTR_GALLERY_ROW_BYTES, SEEK_SET));
    assert(fread(original_row, 1, sizeof(original_row), iso) == sizeof(original_row));
    for(size_t offset = 0; offset < sizeof(original_row); offset += DOTR_GALLERY_SECTOR_BYTES) {
        if(memcmp(view->data + offset, original_row + offset, DOTR_GALLERY_SECTOR_BYTES)) {
            fprintf(stderr, "Original byte mismatch at row %u, sector %zu\n",
                    row, offset / DOTR_GALLERY_SECTOR_BYTES);
            exit(1);
        }
    }
}

static void check_lifetimes(source_t *source, FILE *reference) {
    assert(!dotr_gallery_init(&cache, read_range, source, DOTR_GALLERY_FILE_BYTES));
    dotr_gallery_row_t a = acquire(99);
    dotr_gallery_row_t shared = acquire(96);
    dotr_gallery_row_t b = acquire(100);
    assert(source->calls == 2);
    assert(a.data == shared.data + 3 * DOTR_GALLERY_ROW_BYTES);
    compare_row(reference, source->base, 99, &a);
    compare_row(reference, source->base, 100, &b);

    dotr_gallery_row_t absent = {0};
    assert(dotr_gallery_acquire(&cache, 870, &absent) == -EBUSY);
    assert(!absent.ticket && source->calls == 2);
    assert(dotr_gallery_close(&cache) == -EBUSY);
    assert(dotr_gallery_evict(&cache, 97) == -EBUSY);
    assert(!dotr_gallery_release(&cache, a.ticket));
    assert(dotr_gallery_release(&cache, a.ticket) == -EINVAL);
    assert(dotr_gallery_evict(&cache, 99) == -EBUSY);
    assert(!dotr_gallery_release(&cache, shared.ticket));

    for(enum fault fault = SHORT_READ; fault <= IO_ERROR; ++fault) {
        source->fault = fault;
        assert(dotr_gallery_acquire(&cache, 870, &absent) == -EIO);
        assert(!absent.ticket);
        assert(dotr_gallery_evict(&cache, 100) == -EBUSY);
        assert(cache.slots[0].count + cache.slots[1].count == DOTR_GALLERY_WINDOW_ROWS);
        compare_row(reference, source->base, 100, &b);
    }

    source->fault = GOOD;
    dotr_gallery_row_t tail = acquire(870);
    compare_row(reference, source->base, 870, &tail);
    assert(dotr_gallery_evict(&cache, 864) == -EBUSY);
    uint32_t leases[DOTR_GALLERY_LEASE_COUNT - 2];
    for(unsigned i = 0; i < DOTR_GALLERY_LEASE_COUNT - 2; ++i)
        leases[i] = acquire(870).ticket;
    assert(dotr_gallery_acquire(&cache, 870, &absent) == -ENOSPC);
    for(unsigned i = 0; i < DOTR_GALLERY_LEASE_COUNT - 2; ++i)
        assert(!dotr_gallery_release(&cache, leases[i]));
    assert(!dotr_gallery_release(&cache, b.ticket));
    assert(!dotr_gallery_release(&cache, tail.ticket));
    assert(!dotr_gallery_evict(&cache, 870));
    unsigned reads = source->calls;
    tail = acquire(870);
    assert(source->calls == reads + 1);
    compare_row(reference, source->base, 870, &tail);
    assert(!dotr_gallery_release(&cache, tail.ticket));
    assert(!dotr_gallery_close(&cache));
    assert(dotr_gallery_acquire(&cache, 870, &absent) == -EINVAL);
    puts("PASS shared leases, backpressure, short read, malformed final member, I/O error, eviction and reload");
}

static void check_boundaries(source_t *source, FILE *reference) {
    /* The expected offsets are independent of first_row/window_count. Each
     * cold request names the exact first sector and length in the ISO file. */
    static const struct {
        unsigned row, first_sector, sectors;
        int cold;
    } cases[] = {
        {0,       0, 72, 1},
        {7,       0, 72, 0},
        {8,      72, 72, 1},
        {95,    792, 72, 1},
        {96,    864, 36, 1},
        {99,    864, 36, 0},
        {100,   900, 72, 1},
        {799,  7164, 36, 1},
        {800,  7200, 72, 1},
        {863,  7704, 72, 1},
        {864,  7776, 63, 1},
        {870,  7776, 63, 0},
    };
    assert(!dotr_gallery_init(&cache, read_range, source, DOTR_GALLERY_FILE_BYTES));
    for(size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        unsigned calls = source->calls;
        dotr_gallery_row_t view = acquire(cases[i].row);
        assert(source->calls == calls + cases[i].cold);
        assert(source->last_offset == cases[i].first_sector * DOTR_GALLERY_SECTOR_BYTES);
        assert(source->last_bytes == cases[i].sectors * DOTR_GALLERY_SECTOR_BYTES);
        compare_row(reference, source->base, cases[i].row, &view);
        assert(!dotr_gallery_release(&cache, view.ticket));
    }
    unsigned calls = source->calls;
    dotr_gallery_row_t outside = {0};
    assert(source->last_offset + source->last_bytes == DOTR_GALLERY_FILE_BYTES);
    assert(dotr_gallery_acquire(&cache, 871, &outside) == -EINVAL);
    assert(dotr_gallery_acquire(&cache, UINT32_MAX, &outside) == -EINVAL);
    assert(source->calls == calls && !outside.data && !outside.ticket);
    assert(!dotr_gallery_close(&cache));
    puts("PASS exact sector offsets, sliced byte verification, and rejection beyond EOF");
}

static void check_visible_window(source_t *source, FILE *reference) {
    const unsigned visible_row = 0, spare_row = 100, incoming_row = 870;
    assert(!dotr_gallery_init(&cache, read_range, source, DOTR_GALLERY_FILE_BYTES));
    dotr_gallery_row_t visible = acquire(visible_row);
    dotr_gallery_row_t spare = acquire(spare_row);
    assert(!dotr_gallery_release(&cache, spare.ticket));

    /* Row 0 is the oldest and still on-screen. An incoming picture in a
     * third window must reuse the newer but unreferenced slot instead. */
    unsigned calls = source->calls, pending = source->pending_checks;
    source->visible_ticket = visible.ticket;
    source->visible_row = visible_row;
    dotr_gallery_row_t incoming = acquire(incoming_row);
    source->visible_ticket = 0;
    assert(source->calls == calls + 1 && source->pending_checks == pending + 1);
    compare_row(reference, source->base, visible_row, &visible);
    compare_row(reference, source->base, incoming_row, &incoming);

    dotr_gallery_row_t held = acquire(visible_row);
    assert(held.data == visible.data && source->calls == calls + 1);
    dotr_gallery_row_t absent = {0};
    assert(dotr_gallery_acquire(&cache, spare_row, &absent) == -EBUSY);
    assert(source->calls == calls + 1);
    assert(!dotr_gallery_release(&cache, visible.ticket));
    assert(dotr_gallery_evict(&cache, visible_row) == -EBUSY);
    assert(!dotr_gallery_release(&cache, held.ticket));
    assert(!dotr_gallery_release(&cache, incoming.ticket));
    assert(!dotr_gallery_close(&cache));
    puts("PASS older visible window retained across refill and pending-use operations refused");
}

int main(int argc, char **argv) {
    assert(argc == 3);
    const long lba = strtol(argv[2], NULL, 10);
    source_t source = {.iso = fopen(argv[1], "rb"), .base = lba * DOTR_GALLERY_SECTOR_BYTES};
    FILE *reference = fopen(argv[1], "rb");
    assert(source.iso && reference);
    assert(dotr_gallery_init(&cache, read_range, &source, DOTR_GALLERY_FILE_BYTES - 1) == -EINVAL);
    assert(dotr_gallery_init(&cache, read_range, &source,
                             DOTR_GALLERY_FILE_BYTES + DOTR_GALLERY_SECTOR_BYTES) == -EINVAL);
    assert(!source.calls);
    assert(!dotr_gallery_init(&cache, read_range, &source, DOTR_GALLERY_FILE_BYTES));
    for(unsigned row = 0; row < DOTR_GALLERY_ROWS; ++row) {
        dotr_gallery_row_t view = acquire(row);
        compare_row(reference, source.base, row, &view);
        assert(!dotr_gallery_release(&cache, view.ticket));
    }
    assert(source.calls == 113 && source.bytes == DOTR_GALLERY_FILE_BYTES);
    assert(source.widest == DOTR_GALLERY_WINDOW_BYTES);
    dotr_gallery_row_t invalid = {0};
    assert(dotr_gallery_acquire(&cache, DOTR_GALLERY_ROWS, &invalid) == -EINVAL);
    assert(!invalid.ticket);
    assert(!dotr_gallery_close(&cache));
    printf("PASS rows=%u bytes=%u reads=%u widest=%u capacity=%zu host_object=%zu\n",
           DOTR_GALLERY_ROWS, source.bytes, source.calls, source.widest,
           sizeof(cache.data), sizeof(cache));
    source.calls = source.bytes = source.widest = 0;
    check_lifetimes(&source, reference);
    check_boundaries(&source, reference);
    check_visible_window(&source, reference);
    fclose(reference);
    fclose(source.iso);
    return 0;
}
