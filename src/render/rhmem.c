/* Memory copy and fill (RhMem_*). */

#include "common.h"

#ifdef DOTR_DREAMCAST
/* The shared resident binds compiler libcalls to SH4ZAM. RH returns the
 * end pointer, not the start. Preserve forward propagation for overlaps. */
static inline int separate_spans(const void *a, const void *b, u32 bytes) {
    const u32 x = (u32)a, y = (u32)b;
    return (x > y ? x - y : y - x) >= bytes;
}
#endif

/* Copies `size` bytes; returns the end of the copy. */
u8 *RhMem_CopyMemory(u8 *dst, u8 *src, s32 size) {
#ifdef DOTR_DREAMCAST
    if(size > 0 && separate_spans(dst, src, size)) {
        __builtin_memcpy(dst, src, size);
        return dst + size;
    }
#endif
    if (size > 0) {
        do {
            size -= 1;
            *dst = *src;
            src += 1;
            dst += 1;
        } while (size > 0);
    }
    return dst;
}

/* Copies `count` words; returns the end of the copy. */
void *RhMem_CopyMemory4(void *dest, void *source, s32 count) {
    s32 *dst = dest;
    s32 *src = source;
#ifdef DOTR_DREAMCAST
    if(count > 0 && separate_spans(dst, src, (u32)count * 4)) {
        __builtin_memcpy(dst, src, (u32)count * 4);
        return dst + count;
    }
#endif

    if (count > 0) {
        do {
            count--;
            *dst = *src;
            src++;
            dst++;
        } while (count > 0);
    }
    return dst;
}

/* Copies `count` quadwords; returns the end of the copy. */
void *RhMem_CopyMemory16(void *dest, void *source, s32 count) {
    __int128 *dst = dest;
    __int128 *src = source;
#ifdef DOTR_DREAMCAST
    if(count > 0 && separate_spans(dst, src, (u32)count * 16)) {
        __builtin_memcpy(dst, src, (u32)count * 16);
        return dst + count;
    }
#endif

    if (count > 0) {
        do {
            count -= 1;
            *dst = *src;
            src++;
            dst++;
        } while (count > 0);
    }
    return dst;
}

/* Fills `size` bytes with `value`. */
s8 *RhMem_FillMemory(s8 *dst, s8 value, s32 size) {
#ifdef DOTR_DREAMCAST
    if(size > 0) {
        __builtin_memset(dst, value, size);
        dst += size;
    }
#else
    if (size > 0) {
        do {
            *dst = value;
            size -= 1;
            dst += 1;
        } while (size > 0);
    }
#endif
    return dst;
}

/* Fills `count` words with `val`. */
void *RhMem_FillMemory4(void *dst, s32 val, s32 count) {
    s32 *p = dst;
#ifdef DOTR_DREAMCAST
    if(count > 0 && (u32)val == (u8)val * 0x01010101u) {
        __builtin_memset(dst, val, (u32)count * 4);
        return p + count;
    }
#endif

    while (count > 0) {
        *p++ = val;
        count--;
    }
    return p;
}

/* Fills `count` doublewords with `value`. */
s64 *RhMem_FillMemory8(s64 *dst, s64 value, s32 count) {
    while (count > 0) {
        *dst = value;
        count -= 1;
        dst++;
    }
    return dst;
}
