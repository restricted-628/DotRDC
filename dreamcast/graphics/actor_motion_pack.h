#ifndef DOTR_ACTOR_MOTION_PACK_H
#define DOTR_ACTOR_MOTION_PACK_H

#include "dreamcast/model_rotation_keys.h"

#include <errno.h>
#include <stddef.h>
#include <string.h>

/* Keep XYZ and time exact. Nonrepresentable tracks stay byte-for-byte raw.
 * Moving toward the head is safe: each input key is read before its shorter
 * row is written, and the base is appended only after the final input. */
static inline uint32_t dotr_pack_rotation(uint8_t *out, const uint8_t *in, uint32_t count) {
    if(count < 3 || count > UINT16_MAX)
        return count;
    int32_t lo[3] = {INT32_MAX, INT32_MAX, INT32_MAX};
    int32_t hi[3] = {INT32_MIN, INT32_MIN, INT32_MIN};
    for(uint32_t i = 0; i < count; ++i) {
        int32_t key[4];
        memcpy(key, in + i*16, 16);
        if((uint32_t)key[0] > UINT16_MAX)
            return count;
        for(unsigned a = 0; a < 3; ++a) {
            if(key[a+1] < lo[a]) lo[a] = key[a+1];
            if(key[a+1] > hi[a]) hi[a] = key[a+1];
        }
    }
    uint32_t tag = DOTR_ROTATION_PACKED | count;
    for(unsigned a = 0; a < 3; ++a) {
        if((uint32_t)hi[a] - (uint32_t)lo[a] > UINT16_MAX)
            return count;
        if(hi[a] != lo[a]) tag |= 1u << (a+16);
    }
    uint16_t *row = (void *)out;
    for(uint32_t i = 0; i < count; ++i) {
        int32_t key[4];
        memcpy(key, in + i*16, 16);
        *row++ = (uint16_t)key[0];
        for(unsigned a = 0; a < 3; ++a)
            if(hi[a] != lo[a]) *row++ = (uint16_t)(key[a+1] - lo[a]);
    }
    if((uintptr_t)row & 2u) *row++ = 0;
    memcpy(row, lo, 12);
    return tag;
}

/* The aligned, private member has already retired its GD and decode
 * writers. Validate count boundaries before using any count as a size.
 * Node count is checked independently by the pose binder at sampling. */
static inline int dotr_pack_actor_motion(void *data, size_t bytes, unsigned channels,
                                         size_t *used) {
    if(!data || ((uintptr_t)data & 3u) || !bytes || bytes > 1048576u ||
       (channels != 2 && channels != 3))
        return -EBADMSG;
    uint8_t *in = data, *out = data;
    unsigned channel = 0;
    while(bytes) {
        uint32_t count;
        if(bytes < 4) return -EBADMSG;
        memcpy(&count, in, 4);
        bytes -= 4;
        in += 4;
        if(count > bytes/16u) return -EBADMSG;
        uint32_t tag = channel == 1 ? dotr_pack_rotation(out+4, in, count) : count;
        memcpy(out, &tag, 4);
        out += 4;
        if(tag & DOTR_ROTATION_PACKED) {
            out += dotr_rotation_bytes(tag);
        } else {
            if(out != in) memmove(out, in, count*16u);
            out += count*16u;
        }
        bytes -= count*16u;
        in += count*16u;
        if(++channel == channels) channel = 0;
    }
    if(channel) return -EBADMSG;
    *used = out - (uint8_t *)data;
    return 0;
}
#endif
