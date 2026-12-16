#ifndef DOTR_ACTOR_BLOCK_H
#define DOTR_ACTOR_BLOCK_H

#include "model_range.h"
#include <errno.h>
#define LZ4_STATIC_LINKING_ONLY
#include <lz4.h>

/* Field CPU pages only. The page SHA binds both sizes and the digest of
 * the packed bytes; the ordinary reader authenticates those before decode.
 * Keep the source at the end of the same allocation, aligned for GD DMA. */
#define DOTR_ACTOR_LZ4_TAG UINT32_C(0x80000000)
static inline int dotr_actor_block_layout(const dotr_model_extent_t *page,
        dotr_model_extent_t *wire, size_t *offset, size_t *allocation) {
    unsigned packed = page->stored_bytes & ~DOTR_ACTOR_LZ4_TAG;
    unsigned size = page->logical_bytes;
    if(!(page->stored_bytes & DOTR_ACTOR_LZ4_TAG) || !packed || size > 1048576u ||
       ((packed+2047u)&~2047u) >= size || (page->offset & 0xffffu))
        return -EBADMSG;
    *wire = *page;
    wire->logical_bytes = packed;
    wire->stored_bytes = (packed+2047u)&~2047u;
    *offset = (LZ4_DECOMPRESS_INPLACE_BUFFER_SIZE(size)-packed+31u)&~31u;
    *allocation = (*offset+packed+31u)&~31u;
    return 0;
}

static inline int dotr_actor_block_expand(void *dest, size_t size,
        const void *source, size_t packed) {
    int actual = LZ4_decompress_safe(source, dest, (int)packed, (int)size);
    return actual == (int)size ? 0 : -EBADMSG;
}
#endif
