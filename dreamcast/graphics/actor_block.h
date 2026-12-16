#ifndef DOTR_ACTOR_BLOCK_H
#define DOTR_ACTOR_BLOCK_H

#include "model_range.h"
#include <errno.h>
#include <string.h>
#define LZ4_STATIC_LINKING_ONLY
#include <lz4.h>

/* CPU extents only (inline or paged). The ordinary reader authenticates
 * the exact packed bytes, including the optional track count, before decode.
 * Keep the source at the end of the same allocation, aligned for GD DMA. */
#define DOTR_ACTOR_LZ4_TAG UINT32_C(0x80000000)
#define DOTR_ACTOR_LANES_TAG UINT32_C(0x40000000)
enum { DOTR_ACTOR_TILE_KEYS = 512, DOTR_ACTOR_MAX_TRACKS = 1024,
       DOTR_ACTOR_SCRATCH_WORDS = DOTR_ACTOR_MAX_TRACKS + 4*DOTR_ACTOR_TILE_KEYS };
static inline int dotr_actor_block_layout(const dotr_model_extent_t *page,
        dotr_model_extent_t *wire, size_t *offset, size_t *allocation) {
    unsigned packed = page->stored_bytes & ~(DOTR_ACTOR_LZ4_TAG | DOTR_ACTOR_LANES_TAG);
    unsigned size = page->logical_bytes;
    if(!(page->stored_bytes & DOTR_ACTOR_LZ4_TAG) || !packed || size > 1048576u ||
       ((page->stored_bytes & DOTR_ACTOR_LANES_TAG) && packed <= 4) ||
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

/* After LZ4: one count per track, then tiles of 16 byte lanes. Save the
 * counts and just the current tile. Output can never pass the next tile:
 * at most the entire count table and all previously read keys are emitted. */
static inline int dotr_actor_motion_restore(void *dest, size_t size,
        uint32_t tracks, uint32_t scratch[DOTR_ACTOR_SCRATCH_WORDS]) {
    if(!tracks || tracks > DOTR_ACTOR_MAX_TRACKS ||
       size < tracks*4u || (size-tracks*4u)%16u)
        return -EBADMSG;
    memcpy(scratch, dest, tracks*4u);
    uint8_t *tile = (uint8_t *)(scratch+tracks);
    uint8_t *out = dest;
    const uint8_t *input = out + tracks*4u;
    unsigned left = (size-tracks*4u)/16u, width = 0, index = 0;
    for(unsigned i = 0; i < tracks; ++i) {
        unsigned count = scratch[i];
        if(count > left)
            return -EBADMSG;
        memcpy(out, scratch+i, 4);
        out += 4;
        for(unsigned k = 0; k < count; ++k) {
            if(index == width) {
                width = left < DOTR_ACTOR_TILE_KEYS ? left : DOTR_ACTOR_TILE_KEYS;
                memcpy(tile, input, width*16u);
                input += width*16u;
                index = 0;
            }
            for(unsigned lane = 0; lane < 16; ++lane)
                out[lane] = tile[index + lane*width];
            out += 16;
            ++index;
            --left;
        }
    }
    return left ? -EBADMSG : 0;
}

static inline int dotr_actor_motion_expand(void *dest, size_t size,
        const void *source, size_t packed, uint32_t scratch[DOTR_ACTOR_SCRATCH_WORDS]) {
    uint32_t tracks;
    if(packed <= 4)
        return -EBADMSG;
    memcpy(&tracks, source, 4);
    if(dotr_actor_block_expand(dest, size, (const uint8_t *)source+4, packed-4))
        return -EBADMSG;
    return dotr_actor_motion_restore(dest, size, tracks, scratch);
}
#endif
