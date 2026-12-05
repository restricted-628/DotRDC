#ifndef DOTR_PRACTICE_C500_H
#define DOTR_PRACTICE_C500_H

#include "dreamcast/c500_particles.h"
#include "practice_c500_flash.h"
#include "practice_c500_strip.h"
#include "practice_c500_tail.h"

enum { DOTR_C500_PARTICLES = 6 * 5 + 60 + 3 * 30 };

typedef struct {
    dotr_practice_c500_strip_materials_t strip;
    pvr_poly_hdr_t tail, bolt, spark;
    _Alignas(32) sh4der_kos_overlay_t flash;
} dotr_practice_c500_materials_t;

typedef struct {
    const dotr_practice_c500_materials_t *materials;
    dotr_field_packet_buffer_t *span, flash_span;
    size_t start;
    float x, y;
    dotr_practice_c500_strip_t strip;
    dotr_practice_c500_tail_t tail;
    dotr_practice_c500_flash_t flash;
    _Alignas(32) sh4der_kos_screen_packet_t flash_packet;
    uint16_t keys[DOTR_C500_PARTICLES];
    uint8_t kinds[DOTR_C500_PARTICLES];
    unsigned count;
    int error;
    bool bolt_tint;
} dotr_practice_c500_t;

int dotr_practice_c500_bind(dotr_practice_c500_materials_t *out,
                             const pvr_txr_surface_t cells[2], const pvr_txr_surface_t *atlas);
int dotr_practice_c500_begin(dotr_practice_c500_t *out,
                              const dotr_practice_c500_materials_t *materials,
                              dotr_field_packet_buffer_t *span, float x, float y,
                              const float viewport[4]);
int dotr_practice_c500_finish(dotr_practice_c500_t *out, int invocation);

#endif
