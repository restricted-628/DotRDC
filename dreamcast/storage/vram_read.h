#ifndef DOTR_STORAGE_VRAM_READ_H
#define DOTR_STORAGE_VRAM_READ_H

#include <stddef.h>

typedef struct {
    void *request;
    void *destination;
    size_t bytes;
    size_t file_bytes;
    int fd;
    int cancelled;
} dotr_vram_read_t;
typedef int (*dotr_vram_verify_t)(const void *destination);

/* The scene owns an unsampled texture allocation from before begin until
 * poll returns a terminal result. Use a fresh, zero-initialized reader.
 * The private asset is a complete, sector-sized file with no CPU tail fixup.
 * Call from one scene owner. Native code validates the asset before binding
 * and separately retires every render ticket before releasing the surface. */
int dotr_vram_read_begin(dotr_vram_read_t *read, const char *path,
                         void *vram, size_t bytes, size_t capacity);

/* For cooked archive members: offset and bytes are whole sectors within the
 * exact named file. capacity starts at vram (not the start of its parent
 * allocation). Never round up into the next member or surface. */
int dotr_vram_read_range_begin(dotr_vram_read_t *read, const char *path,
                               size_t file_bytes, size_t offset, void *vram,
                               size_t bytes, size_t capacity);

/* Zero publishes the complete transfer. An optional verifier runs after
 * request destruction, with the file still open for the final media check.
 * -EAGAIN keeps the destination busy. Other errors retire it unpublished. */
int dotr_vram_read_poll(dotr_vram_read_t *read, dotr_vram_verify_t verify);

/* Prevent publication, then poll until the driver relinquishes the surface. */
void dotr_vram_read_cancel(dotr_vram_read_t *read);

#endif
