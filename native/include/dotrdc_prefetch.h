#ifndef DOTRDC_PREFETCH_H
#define DOTRDC_PREFETCH_H
#include <stddef.h>
#include <stdint.h>
#include <sh4zam/shz_mem.h>
/* Cache hints only, after admission/I/O retirement. Never issue PREF to VRAM,
 * uncached aliases, OCRAM or store-queue addresses. No ownership fence. */
static inline void dotrdc_prefetch(const void *base,size_t bytes,size_t offset) {
    if(!base||offset>=bytes)return;
    const uint8_t *p=(const uint8_t *)base+offset;
#if SHZ_BACKEND == SHZ_SH4
    if((uintptr_t)p<0x8c000000u||(uintptr_t)p>=0x8d000000u)return;
#endif
    SHZ_PREFETCH(p);
}
#endif
