#ifndef DOTR_PRACTICE_MARKER_H
#define DOTR_PRACTICE_MARKER_H
#include "retained_field.h"
#include "dreamcast/marker_draw.h"

typedef struct {
    dotr_field_packet_buffer_t *span;
    const pvr_poly_hdr_t *material;
    size_t start, bytes;
    float origin_x, origin_y;
    int error;
    bool invoked;
} dotr_practice_marker_t;

void dotr_practice_marker_bind(pvr_poly_hdr_t *material);
int dotr_practice_marker_begin(dotr_practice_marker_t *out, dotr_field_packet_buffer_t *span,
                               const pvr_poly_hdr_t *material, float x, float y);
int dotr_practice_marker_finish(dotr_practice_marker_t *out, int invocation);
#endif
