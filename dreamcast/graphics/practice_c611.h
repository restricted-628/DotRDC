#ifndef DOTR_PRACTICE_C611_H
#define DOTR_PRACTICE_C611_H
#include "duel_window_media.h"
#include "retained_field.h"

typedef struct {
    dotr_field_packet_buffer_t *span;
    const pvr_poly_hdr_t *slash, *wave, *flash, *previous;
    size_t start, next;
    float x, y;
    uint8_t rgb[3];
    int error;
    bool tinted, invoked;
} dotr_practice_c611_t;
int dotr_practice_c611_begin(dotr_practice_c611_t *, dotr_field_packet_buffer_t *,
                             const pvr_poly_hdr_t *, const pvr_poly_hdr_t *,
                             const pvr_poly_hdr_t *, float x, float y);
int dotr_practice_c611_end(dotr_practice_c611_t *, dotr_duel_effect_palette_t *, int);
#endif
