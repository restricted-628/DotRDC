#ifndef DOTR_REPLAY_COPY_H
#define DOTR_REPLAY_COPY_H

#include <stdint.h>
#include <string.h>
#ifdef __sh__
#include <sh4zam/shz_mem.h>
#endif

/* Disjoint CPU packet buffers only. Preserve XMTRX and leave store queues
 * to the later PVR submission. Do not round up the last occupied span. */
static inline void dotr_replay_copy_raw(void *dst, const void *src, size_t bytes) {
    if(!bytes) return;
#ifdef __sh__
    if(!(((uintptr_t)dst | (uintptr_t)src | bytes) & 7u)) {
        shz_memcpy8(dst, src, bytes);
        return;
    }
#endif
    memcpy(dst, src, bytes);
}
#if defined(DOTR_DC_REPLAY_TRACE) || defined(DOTR_DC_PVR_TRACE)
void dotr_trace_world_phase(const char *phase, int revealing);
#else
#define dotr_trace_world_phase(phase, revealing) ((void)0)
#endif
#ifdef DOTR_DC_REPLAY_TRACE
/* The display owner times only CPU copies during world recording. */
void dotr_trace_replay_copy(void *dst, const void *src, size_t bytes);
#define dotr_replay_copy dotr_trace_replay_copy
#else
#define dotr_replay_copy dotr_replay_copy_raw
#endif
#endif
