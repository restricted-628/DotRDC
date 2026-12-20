#ifndef DOTR_RENDER_CACHE_H
#define DOTR_RENDER_CACHE_H
#include <stdint.h>

/* Application-owned CPU scratch only. Never a DMA/TA source, fiber stack,
 * or SDK .ocram allocation. Modes are selected once before driver startup. */
#ifndef DOTR_RENDER_CACHE_MODE
#define DOTR_RENDER_CACHE_MODE 0
#endif
#if DOTR_RENDER_CACHE_MODE < 0 || DOTR_RENDER_CACHE_MODE > 3
#error Unsupported render cache mode
#endif
#define DOTR_RENDER_CACHE_OCRAM (DOTR_RENDER_CACHE_MODE==1 || DOTR_RENDER_CACHE_MODE==2)
enum { DOTR_RENDER_CACHE_BYTES=8192, DOTR_RENDER_CACHE_ENTRIES=512 };
static inline uintptr_t dotr_render_cache_address(unsigned mode) {
    /* SH7750 RAM areas split by A13 normally and A25 under OCINDEX. */
    return mode==2?UINT32_C(0x7dfff000):mode==1?UINT32_C(0x7c001000):0;
}
static inline uint32_t dotr_render_cache_bits(unsigned mode) {
    return mode==2?0xa0u:mode==1?0x20u:mode==3?0x80u:0;
}
#endif
