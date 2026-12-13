#ifndef DOTR_RH2_SPAN_H
#define DOTR_RH2_SPAN_H
#include <stdint.h>

/* Validate the entire pack before rewriting a single offset. */
static inline u32 rh2_size(const u32 *h,u32 left) {
    if (!h || ((uintptr_t)h & 3) || left<0x60 || h[0]!=0x324852 || h[3]) return 0;
    u32 size=h[2], table=h[4], count=h[0x58/4];
    if (size<0x60 || size>left || (uintptr_t)h>UINTPTR_MAX-(size-1) ||
        (size&15) || table<0x60 || (table&3) ||
        table>size || count>(size-table)/48) return 0;
    const u32 *p=h+table/4;
    for (u32 i=0;i<count;i++,p+=12)
        if (p[1]>=size) return 0;
    return size;
}

/* CPU-only RH2 view for registry and loose model reads. Use unsigned SH-4
 * addresses (including P1/P2); no GS address assignment or packet cursor.
 * Pack callers have already preflighted every block before this step. */
static inline void rh2_bind_validated(u32 *h) {
    u32 *p = h + h[4] / 4;
    for (u32 i = 0; i < h[0x58 / 4]; ++i, p += 12)
        p[1] += (u32)(uintptr_t)h;
    h[3] = (u32)(uintptr_t)h;
}

static inline int rh2_bind(u32 *h, u32 left) {
    if (!rh2_size(h, left)) return 0;
    rh2_bind_validated(h);
    return 1;
}

#endif
