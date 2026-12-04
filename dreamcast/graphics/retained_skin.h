#ifndef DOTR_RETAINED_SKIN_H
#define DOTR_RETAINED_SKIN_H

#include "model_vertex.h"

typedef struct {
    uint16_t material, count;
    dotr_model_influence_t influences[];
} dotr_packed_skin_row_t;

static inline size_t dotr_packed_skin_row_bytes(const dotr_packed_skin_row_t *row) {
    return sizeof(*row) + row->count * sizeof(*row->influences);
}

static inline bool dotr_packed_skin_uses_weights(const dotr_packed_skin_row_t *row) {
    return row->count != 1 || row->influences[0].weight != 4096;
}

#endif
