#ifndef DOTR_LOCAL_BURST_H
#define DOTR_LOCAL_BURST_H
/* The frame scheduler builds a descriptor on its stack. The emitter
 * consumes it synchronously and writes the particle slots in the caller's
 * pool. The two decompiled views of that pool share the SH-4 layout. */
#ifdef DOTR_DREAMCAST_MODULE
#define DOTR_RING_BURST(ee, local, record, duration, lift, desc) do { \
    _Static_assert(__builtin_offsetof(__typeof__(*(desc).e), pool) == 8 && \
                   __builtin_offsetof(__typeof__(*(desc).e), count) == 0x1d && \
                   __builtin_offsetof(__typeof__(*((record *)0)->sys), count) == 0x1d, \
                   "ring pool/slot geometry"); \
    record request = { .sys = (void *)(desc).e, .duration = (desc).n, \
        .mask = (desc).m, .speed = (desc).a, .lift = (desc).b, .radius = (desc).c, \
        .cx = (desc).pos.x, .cy = (desc).pos.y, .cz = (desc).pos.z }; \
    (local)(&request); \
} while (0)
#else
#define DOTR_RING_BURST(ee, local, record, duration, lift, desc) (ee)(&(desc))
#endif
#endif
