#ifndef DOTR_GALLERY_WINDOW_H
#define DOTR_GALLERY_WINDOW_H

#include <stddef.h>
#include <stdint.h>

enum {
    DOTR_GALLERY_SECTOR_BYTES = 2048,
    DOTR_GALLERY_ROW_BYTES = 0x4800,
    DOTR_GALLERY_ROWS = 871,
    DOTR_GALLERY_FILE_BYTES = DOTR_GALLERY_ROWS * DOTR_GALLERY_ROW_BYTES,
    DOTR_GALLERY_WINDOW_ROWS = 8,
    DOTR_GALLERY_WINDOW_BYTES = DOTR_GALLERY_WINDOW_ROWS * DOTR_GALLERY_ROW_BYTES,
    DOTR_GALLERY_WINDOW_COUNT = 2,
    DOTR_GALLERY_LEASE_COUNT = 16
};

/* Seek/read an exact file-relative range. Return bytes transferred or a
 * negative error. The call returns after all accesses to dst have retired. */
typedef int (*dotr_gallery_read_fn)(void *source, uint32_t offset, void *dst,
                                    size_t bytes);

typedef struct {
    const uint8_t *data;
    size_t row_bytes;
    uint32_t ticket;
} dotr_gallery_row_t;

typedef struct {
    void *destination;
    uint32_t offset, ticket;
    unsigned bytes;
} dotr_gallery_fetch_t;

typedef struct {
    unsigned first, count;
    uint16_t refs, verified;
} dotr_gallery_slot_t;

typedef struct {
    uint32_t ticket;
    unsigned slot;
} dotr_gallery_lease_t;

typedef struct {
    _Alignas(32) uint8_t data[DOTR_GALLERY_WINDOW_COUNT][DOTR_GALLERY_WINDOW_BYTES];
    dotr_gallery_read_fn read;
    void *source;
    unsigned native_vq;
    const uint32_t *native_crc32; /* optional test-only oracle, not the file format */
    uint32_t issued, loading_ticket;
    unsigned older, loading, loading_rows;
    int initialized;
    unsigned single_rows;
    dotr_gallery_slot_t slots[DOTR_GALLERY_WINDOW_COUNT * DOTR_GALLERY_WINDOW_ROWS];
    dotr_gallery_lease_t leases[DOTR_GALLERY_LEASE_COUNT];
} dotr_gallery_cache_t;

#ifdef DOTR_TEST_ASSET_HASHES
/* Test-only readback of a retired PICTURE.VQ row. */
uint32_t dotr_gallery_vram_crc32(const volatile uint32_t *row);
#endif

/* Use one serialized game-thread owner and an immutable, retained PICTURE.MRG
 * source. On fresh storage initialize issued and initialized to zero. The
 * initializer resets all other metadata, and only a completed read makes
 * rows visible. Close after reads and leases retire. Reopen preserves issued. */
int dotr_gallery_init(dotr_gallery_cache_t *cache, dotr_gallery_read_fn read,
                      void *source, size_t file_bytes);
/* Initialize for an external, asynchronously pumped queue. A miss from
 * acquire returns -EAGAIN until the file owner retires a staged fetch. */
int dotr_gallery_init_queued(dotr_gallery_cache_t *cache, size_t file_bytes);
/* The native archive is a distinct, immutable source. Its checked manifest
 * supplies one CRC-32 per row and stays alive until the cache closes. */
int dotr_gallery_init_native_queued(dotr_gallery_cache_t *cache, size_t file_bytes,
                                     const uint32_t *checksums, size_t rows);
/* A duel deals scattered IDs. Use the same storage as sixteen independent
 * nine-sector rows rather than two sequential gallery windows. */
int dotr_gallery_init_duel(dotr_gallery_cache_t *cache, size_t file_bytes,
                           const uint32_t *checksums, size_t rows);
/* Return 1 for a resident window, 0 with a prepared fetch, or negative errno.
 * A prepared destination remains private until finish. If submission fails,
 * the owner finishes with a negative error and no request. Otherwise finish
 * is legal only after the GD request, driver callback and all writes have retired. */
int dotr_gallery_prepare(dotr_gallery_cache_t *cache, unsigned row,
                         dotr_gallery_fetch_t *fetch);
int dotr_gallery_finish(dotr_gallery_cache_t *cache, uint32_t ticket,
                        int transferred);

/* Acquire one validated row of the cache's configured format. Keep its ticket live until every CPU and
 * device user has stopped reading data. Each ticket has one final releaser.
 * Misses never displace a referenced window. A failed load publishes nothing.
 * Integer functions return zero on success or a negative errno. */
int dotr_gallery_acquire(dotr_gallery_cache_t *cache, unsigned row,
                         dotr_gallery_row_t *result);
int dotr_gallery_release(dotr_gallery_cache_t *cache, uint32_t ticket);
int dotr_gallery_evict(dotr_gallery_cache_t *cache, unsigned row);
int dotr_gallery_close(dotr_gallery_cache_t *cache);

#endif
