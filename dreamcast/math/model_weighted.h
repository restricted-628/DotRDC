#ifndef DOTR_MODEL_WEIGHTED_H
#define DOTR_MODEL_WEIGHTED_H

#include "model_vertex.h"

typedef struct {
    uint16_t material, count;
    dotr_model_influence_t influences[];
} dotr_packed_skin_row_t;

static inline size_t dotr_packed_skin_row_bytes(const dotr_packed_skin_row_t *row) {
    return sizeof(*row) + row->count * sizeof(*row->influences);
}

/* An admitted packed run, with variable numbers of influences per row. */
void dotr_model_weighted_span(const dotr_model_nonpoint_t *method,
                              const dotr_model_joint_t *joints, size_t joint_count,
                              const uint8_t *cursor, size_t count,
                              const dotr_model_material_t *materials,
                              dotr_model_vertex_t *vertices, bool *accepted);

#endif
