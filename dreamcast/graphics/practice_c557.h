#ifndef DOTR_PRACTICE_C557_H
#define DOTR_PRACTICE_C557_H

#include "dreamcast/c557_draw.h"
#include "retained_field.h"

#include <sh4der_kos_overlay.h>

#ifdef DOTR_DREAMCAST_PRACTICE_C523
enum { DOTR_C557_QUADS = 22 * 34 }; /* Rule 023: 22 targets, 34 motes each. */
#else
enum { DOTR_C557_QUADS = 2 * 64 + 3 * 60 + 2 * 8 };
#endif

typedef struct {
    pvr_poly_hdr_t rain, spark, flame, flame_over;
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    pvr_poly_hdr_t motes[16];
#endif
    _Alignas(32) sh4der_kos_screen_packet_t invert;
} dotr_practice_c557_materials_t;

typedef struct {
    const dotr_practice_c557_materials_t *materials;
    dotr_field_packet_buffer_t *span;
    size_t start;
#ifdef DOTR_DREAMCAST_PRACTICE_C523
    size_t anchor_bytes, anchor_offset;
    unsigned anchor_index;
#endif
    float x, y;
    unsigned count;
    int error;
    uint16_t keys[DOTR_C557_QUADS];
    uint8_t kinds[DOTR_C557_QUADS];
} dotr_practice_c557_t;

int dotr_practice_c557_bind(dotr_practice_c557_materials_t *out, const pvr_txr_surface_t *atlas);
#ifdef DOTR_DREAMCAST_PRACTICE_C523
int dotr_practice_c523_bind(dotr_practice_c557_materials_t *out, const pvr_txr_surface_t *atlas);
/* C603 writes its private, internally sorted card group between these calls. */
int dotr_practice_c523_anchor_begin(dotr_practice_c557_t *out);
int dotr_practice_c523_anchor_end(dotr_practice_c557_t *out);
#endif
int dotr_practice_c557_begin(dotr_practice_c557_t *out, const dotr_practice_c557_materials_t *materials,
                              dotr_field_packet_buffer_t *span, float origin_x, float origin_y);
int dotr_practice_c557_finish(dotr_practice_c557_t *out, int invocation);

#endif
