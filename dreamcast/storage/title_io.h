#ifndef DOTR_STORAGE_TITLE_IO_H
#define DOTR_STORAGE_TITLE_IO_H

#include "model_range.h"

/* The scene adapter delegates to the Graphics title writer. It returns only
 * after it has copied or uploaded the chunk and retired its source use. */
typedef int (*dotr_title_write_t)(void *owner, uint64_t generation, uint32_t current_medium,
                                  unsigned member, size_t offset, const void *data, size_t bytes);

typedef struct {
    dotr_model_reader_t reader;
    dotr_title_write_t write;
    dotr_model_verify_t verify;
    void *owner;
    void *scratch;
    uint64_t generation;
    uint32_t medium;
    uint32_t read_generation;
    unsigned next;
} dotr_title_io_t;

/* Zero-initialize the owner and keep it, the sink, and the 32-byte-aligned
 * scratch exclusively on the scene thread until completion or cancel.
 * Generation identifies the exact Graphics reservation. */
int dotr_title_io_begin(dotr_title_io_t *io, void *owner, uint64_t generation,
    uint32_t medium, void *scratch, size_t capacity, dotr_model_verify_t verify,
    dotr_title_write_t write);

/* Zero means the sink has accepted all verified chunks. The scene owner
 * separately publishes the asset set. On EAGAIN pump SzFile and retry.
 * On a terminal error the scene owner aborts the matching reservation. */
int dotr_title_io_poll(dotr_title_io_t *io, uint32_t current_medium);
int dotr_title_io_cancel(dotr_title_io_t *io);

#endif
