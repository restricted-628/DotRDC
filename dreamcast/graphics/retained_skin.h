#ifndef DOTR_RETAINED_SKIN_H
#define DOTR_RETAINED_SKIN_H

#include "model_weighted.h"

static inline bool dotr_packed_skin_uses_weights(const dotr_packed_skin_row_t *row) {
    return row->count != 1 || row->influences[0].weight != 4096;
}

#endif
