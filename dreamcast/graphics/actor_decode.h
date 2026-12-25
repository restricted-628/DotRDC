#ifndef DOTR_ACTOR_DECODE_H
#define DOTR_ACTOR_DECODE_H

#include "actor_block.h"
#include "dreamcast/block_workers.h"
#include <stdbool.h>

_Static_assert(DOTR_ACTOR_SCRATCH_WORDS*sizeof(uint32_t) == DOTR_BLOCK_SCRATCH,
               "keep executor scratch matched to actor motion tiles");
typedef struct {
    lz4_block_job_t job;
    uint32_t tracks;
    bool submitted;
} dotr_actor_decode_t;

static inline int restore_actor_motion(void *output, size_t bytes, void *scratch,
                                       size_t capacity, void *data) {
    if(capacity < DOTR_ACTOR_SCRATCH_WORDS * sizeof(uint32_t))
        return ENOSPC;
    return -dotr_actor_motion_restore(output, bytes, *(uint32_t *)data, scratch);
}

/* The authenticated tail remains in staging across queue pressure. Save the
 * track count before the overlapping decode can overwrite it. */
static inline int actor_decode_begin(dotr_actor_decode_t *op, void *output, size_t size,
                                     const void *source, size_t packed, bool lanes) {
    if(lanes) {
        if(packed <= 4)
            return -EBADMSG;
        memcpy(&op->tracks, source, 4);
        source = (const uint8_t *)source + 4;
        packed -= 4;
    }
    op->job = (lz4_block_job_t){
        .source = source, .source_bytes = packed,
        .destination = output, .destination_bytes = size,
        .consume = lanes ? restore_actor_motion : NULL, .data = &op->tracks
    };
    return 0;
}

static inline int actor_decode_step(dotr_actor_decode_t *op, bool closing) {
    if(!op->submitted) {
        if(closing)
            return 0;
        if(dotr_block_submit(LZ4_BLOCK_DECODE, &op->job) < 0)
            return -errno;
        op->submitted = true;
    }
    if(closing)
        (void)lz4_block_cancel(&op->job);
    int rc = lz4_block_poll(&op->job, NULL);
    if(!rc)
        return -EAGAIN;
    op->submitted = false;
    op->job.source = NULL;
    return closing || rc > 0 ? 0 : -EBADMSG;
}

#endif
