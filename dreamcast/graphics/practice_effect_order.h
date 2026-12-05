#ifndef DOTR_PRACTICE_EFFECT_ORDER_H
#define DOTR_PRACTICE_EFFECT_ORDER_H

#include "retained_field.h"

#include <errno.h>
#include <string.h>

enum {
    DOTR_EFFECT_LAST_OT_KEY = (1u << 12) - 2,
    DOTR_EFFECT_QUAD_BYTES = 4 * sizeof(pvr_vertex_t),
};

static inline uint16_t dotr_effect_ot_key(uint32_t key) {
    return key > DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : key;
}

static inline void dotr_effect_order(const uint16_t *keys, unsigned count, uint16_t *order) {
    /* Equal OT keys replay last inserted first. Walk backwards so insertion
     * into the order array does not shift a run of equal depths. */
    for(unsigned i = count, used = 0; i; ++used) {
        const unsigned draw = --i;
        unsigned j = used;
        for(; j && keys[order[j - 1]] < keys[draw]; --j)
            order[j] = order[j - 1];
        order[j] = draw;
    }
}

static inline void dotr_effect_permute_quads(uint8_t *base, uint16_t *order, unsigned count) {
    uint8_t saved[DOTR_EFFECT_QUAD_BYTES];
    for(unsigned i = 0; i < count; ++i) {
        if(order[i] == i)
            continue;
        memcpy(saved, base + i * DOTR_EFFECT_QUAD_BYTES, sizeof(saved));
        unsigned j = i;
        while(order[j] != i) {
            const unsigned source = order[j];
            memcpy(base + j * DOTR_EFFECT_QUAD_BYTES, base + source * DOTR_EFFECT_QUAD_BYTES, sizeof(saved));
            order[j] = j;
            j = source;
        }
        memcpy(base + j * DOTR_EFFECT_QUAD_BYTES, saved, sizeof(saved));
        order[j] = j;
    }
}

/* The span already contains contiguous raw vertices above bytes. Reorder
 * those in place and insert one header per adjacent material run. */
static inline int dotr_effect_finish_quads(dotr_field_packet_buffer_t *span, const uint16_t *keys,
                                            const uint8_t *kinds, unsigned count,
                                            const pvr_poly_hdr_t *const *materials,
                                            uint16_t *order, uint8_t *sorted_kinds) {
    dotr_effect_order(keys, count, order);
    unsigned runs = 0;
    for(unsigned i = 0; i < count; ++i) {
        sorted_kinds[i] = kinds[order[i]];
        runs += !i || sorted_kinds[i] != sorted_kinds[i - 1];
    }

    const size_t end = span->bytes + count * DOTR_EFFECT_QUAD_BYTES + runs * sizeof(pvr_poly_hdr_t);
    if(end > span->capacity)
        return -ENOSPC;
    uint8_t *base = (uint8_t *)span->packets + span->bytes;
    dotr_effect_permute_quads(base, order, count);
    uint8_t *next = (uint8_t *)span->packets + end;
    for(unsigned i = count; i; --i) {
        const unsigned entry = i - 1;
        next -= DOTR_EFFECT_QUAD_BYTES;
        memmove(next, base + entry * DOTR_EFFECT_QUAD_BYTES, DOTR_EFFECT_QUAD_BYTES);
        if(!entry || sorted_kinds[entry - 1] != sorted_kinds[entry]) {
            next -= sizeof(pvr_poly_hdr_t);
            memcpy(next, materials[sorted_kinds[entry]], sizeof(pvr_poly_hdr_t));
        }
    }
    span->bytes = end;
    return 0;
}

#endif
