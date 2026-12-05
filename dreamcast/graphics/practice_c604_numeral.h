#ifndef DOTR_PRACTICE_C604_NUMERAL_H
#define DOTR_PRACTICE_C604_NUMERAL_H

#include "dreamcast/c604_numeral.h"
#include "retained_field.h"

typedef struct {
    const pvr_poly_hdr_t *material;
    dotr_field_packet_buffer_t *span;
    size_t original_bytes;
    float origin_x, origin_y;
    dotr_c604_numeral_t digits[5];
    unsigned count;
    int error;
} dotr_practice_c604_numeral_t;

/* The practice window generation owns the immutable PAL4 image/palette.
 * Pass its live surface and keep the loan through final sampling. */
int dotr_practice_c604_numeral_bind(pvr_poly_hdr_t *out, const pvr_txr_surface_t *surface);
/* Place the finished zero-key group in the source-ordered pass with the
 * other clash primitives. The origin maps GS pixels to physical PVR XY. */
int dotr_practice_c604_numeral_begin(dotr_practice_c604_numeral_t *capture,
                                     const pvr_poly_hdr_t *material, dotr_field_packet_buffer_t *span,
                                     float origin_x, float origin_y);
int dotr_practice_c604_numeral_finish(dotr_practice_c604_numeral_t *capture, int invocation);

#endif
