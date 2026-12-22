#ifndef DOTR_MODEL_ROTATION_KEYS_H
#define DOTR_MODEL_ROTATION_KEYS_H

#include <stdint.h>

/* Private, post-decode board representation, never an archive format.
 * The raw track count cannot reach bit 31 in the 1 MiB member envelope.
 * Bits 16..18 select nonconstant axes, low 16 bits hold the key count.
 * Each row starts with a 16-bit tick followed by unsigned offsets from
 * the signed minima at the end of the track. Pad the rows to a word. */
#define DOTR_ROTATION_PACKED UINT32_C(0x80000000)

static inline unsigned dotr_rotation_stride(uint32_t tag) {
    return 1 + ((tag >> 16) & 1) + ((tag >> 17) & 1) + ((tag >> 18) & 1);
}

/* Offset of the three signed minima, in uint16_t row elements. */
static inline unsigned dotr_rotation_base_offset(unsigned count, unsigned stride) {
    return (count * stride + 1u) & ~1u;
}

static inline unsigned dotr_rotation_bytes(uint32_t tag) {
    return 2u * dotr_rotation_base_offset((uint16_t)tag, dotr_rotation_stride(tag)) + 12u;
}

static inline uint32_t dotr_rotation_tick(const void *data, uint32_t tag, unsigned index) {
    const uint16_t *rows = data;
    return rows[index * dotr_rotation_stride(tag)];
}

static inline uint32_t dotr_rotation_key(const void *data, uint32_t tag, unsigned index,
                                         int angle[3]) {
    const uint16_t *row = (const uint16_t *)data + index * dotr_rotation_stride(tag);
    const uint32_t tick = *row++;
    __builtin_memcpy(angle, (const uint8_t *)data + dotr_rotation_bytes(tag) - 12, 12);
    for(unsigned a = 0; a < 3; ++a)
        if(tag & (1u << (16+a)))
            angle[a] += *row++;
    return tick;
}
#endif
