#ifndef DOTR_REPLAY_COPY_H
#define DOTR_REPLAY_COPY_H

#include <stdint.h>
#include <string.h>
#ifdef __sh__
#include <sh4zam/shz_mem.h>
#endif

/* Disjoint CPU packet buffers only. Preserve XMTRX and leave store queues
 * to the later PVR submission. Do not round up the last occupied span. */
static inline void dotr_replay_copy(void *dst, const void *src, size_t bytes) {
    if(!bytes) return;
#ifdef __sh__
    if(!(((uintptr_t)dst | (uintptr_t)src | bytes) & 7u)) {
        shz_memcpy8(dst, src, bytes);
        return;
    }
#endif
    memcpy(dst, src, bytes);
}
#endif
