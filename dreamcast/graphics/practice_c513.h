#ifndef DOTR_PRACTICE_C513_H
#define DOTR_PRACTICE_C513_H

#include "dreamcast/c513_draw.h"
#include "practice_c604_numeral.h"

enum { DOTR_C513_BATCH_QUADS = 2 * (60 + 60 + 4 + 64) };

typedef struct {
    dotr_field_packet_buffer_t *span;
    size_t start;
    float x, y;
    unsigned count;
    int status;
    uint16_t keys[DOTR_C513_BATCH_QUADS];
    uint8_t kinds[DOTR_C513_BATCH_QUADS];
} dotr_practice_c513_t;

/* One record for the whole game frame, shared by the two possible invokes. */
void dotr_practice_c513_begin(dotr_practice_c513_t *out, dotr_field_packet_buffer_t *span,
                              float x, float y);
int dotr_practice_c513_open(dotr_practice_c513_t *out);
int dotr_practice_c513_close(dotr_practice_c513_t *out, int invocation);
int dotr_practice_c513_finish(dotr_practice_c513_t *out,
                               const pvr_poly_hdr_t materials[DOTR_C604_QUAD_COUNT],
                               const pvr_poly_hdr_t *spark);

#endif
