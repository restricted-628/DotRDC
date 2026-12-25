#ifndef DOTR_MODEL_RANGE_H
#define DOTR_MODEL_RANGE_H

#include <stddef.h>
#include <stdint.h>

enum {
    DOTR_MODEL_SECTOR_BYTES = 2048,
    /* Cooked texture band / staging capacity, not the GD command limit. */
    DOTR_MODEL_READ_BYTES = 16 * DOTR_MODEL_SECTOR_BYTES,
    DOTR_MODEL_DIGEST_BYTES = 32
};

typedef struct {
    uint32_t offset;
    uint32_t logical_bytes;
    uint32_t stored_bytes;
    uint8_t sha256[DOTR_MODEL_DIGEST_BYTES];
} dotr_model_extent_t;

/* Only the offline-indexed resident tables use these locators. On-disc
 * ACTORS pages and the reader ABI always retain full wire extents. */
#ifdef DOTR_COMPACT_INDEX
#ifdef DOTR_TEST_ASSET_HASHES
#error Diagnostic readers require the full generated digest tables
#endif
typedef struct { uint32_t offset, logical_bytes, stored_bytes; } dotr_locator_t;
#define DOTR_RANGE_PTR(row) (&(const dotr_model_extent_t){ \
    (row).offset, (row).logical_bytes, (row).stored_bytes, {0} })
#else
typedef dotr_model_extent_t dotr_locator_t;
#define DOTR_RANGE_PTR(row) (&(row))
#endif

/* A disposable DMA input can own its last partial sector. A sub-sector
 * record already takes one request; don't grow it just to avoid a copy. */
static inline size_t dotr_model_input_capacity(const dotr_model_extent_t *extent, int disposable) {
    return disposable && extent->logical_bytes > DOTR_MODEL_SECTOR_BYTES
        ? extent->stored_bytes : (extent->logical_bytes + 31u) & ~31u;
}

typedef int (*dotr_model_verify_t)(const void *data, size_t bytes,
                                   const uint8_t expected[DOTR_MODEL_DIGEST_BYTES]);

typedef struct {
    _Alignas(32) dotr_model_extent_t extent;
    const char *path;
    uint8_t *destination;
    dotr_model_verify_t verify;
    uint32_t package_bytes;
    uint32_t generation;
    uint32_t file_ticket;
    uint32_t committed;
    uint32_t direct_bytes;
    uint32_t read_bytes;
    int result;
    unsigned leased;
} dotr_model_reader_t;

/* Zero-initialize the reader. Operate on it exclusively on the SzFile owner
 * thread. Keep the path and destination alive through release/discard. Each
 * successful begin returns a fresh generation. The destination is private
 * until acquire succeeds, and immutable while the holder can sample it.
 * Capacity grants writable space including sector padding when it fits.
 * Acquire always covers only logical_bytes. */
int dotr_model_begin(dotr_model_reader_t *reader, const char *path, uint32_t package_bytes,
                     const dotr_model_extent_t *extent, void *destination, size_t capacity,
                     dotr_model_verify_t verify, uint32_t *generation);

/* Call outside the SzFile pump. Returns -EAGAIN while any reads remain.
 * Game assets are checked at build time. Tests may inject a verifier of
 * the logical payload (nonzero on match); normal reads pass NULL. */
int dotr_model_poll(dotr_model_reader_t *reader, uint32_t generation);
int dotr_model_cancel(dotr_model_reader_t *reader, uint32_t generation);
int dotr_model_acquire(dotr_model_reader_t *reader, uint32_t generation,
                       const void **data, size_t *bytes);
/* Requires a lease. Use discard for a completed but unleased request. */
int dotr_model_release(dotr_model_reader_t *reader, uint32_t generation);
int dotr_model_discard(dotr_model_reader_t *reader, uint32_t generation);

#endif
