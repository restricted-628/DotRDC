#ifndef DOTR_PRACTICE_C605_FLAKES_H
#define DOTR_PRACTICE_C605_FLAKES_H

#include "retained_field.h"

typedef struct {
    pvr_sprite_hdr_t cells[8];
} dotr_practice_c605_materials_t;

typedef struct {
    const dotr_practice_c605_materials_t *materials;
    dotr_field_packet_buffer_t *span;
    uint8_t *next, *end;
    size_t original_bytes, remaining;
    float origin_x, origin_y;
    unsigned cell, gain, count;
    int error;
} dotr_practice_c605_flakes_t;

/* The eight headers all borrow addresses in one existing 128x64 DUELFX
 * surface. Keep its render generation through the last sample. */
int dotr_practice_c605_flakes_bind(dotr_practice_c605_materials_t *out,
                                   const pvr_txr_surface_t *defeat);
/* Capture a contiguous run of zero-key flake emissions. The caller
 * keeps this run in order relative to the other C605 primitives and
 * exclusively owns span until finish. */
int dotr_practice_c605_flakes_begin(dotr_practice_c605_flakes_t *capture,
                                    const dotr_practice_c605_materials_t *materials,
                                    dotr_field_packet_buffer_t *span, float origin_x, float origin_y);
int dotr_practice_c605_flakes_finish(dotr_practice_c605_flakes_t *capture, int invocation);

#endif
