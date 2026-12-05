#ifndef DOTR_PRACTICE_C612_H
#define DOTR_PRACTICE_C612_H

#include "dreamcast/c612_draw.h"
#include "retained_field.h"

enum {
    DOTR_C612_WAVES = 4 * 256,
    DOTR_C612_FLAMES = 2 * 8,
    DOTR_C612_WAVE_GAINS = 8,
};

typedef struct {
    pvr_sprite_hdr_t wave[DOTR_C612_WAVE_GAINS], flame[2];
} dotr_practice_c612_materials_t;

typedef struct {
    const dotr_practice_c612_materials_t *materials;
    dotr_field_packet_buffer_t *span;
    size_t start, next;
    float x, y;
    unsigned waves, flames, wave_groups;
    uint8_t previous_gain, flame_kinds[DOTR_C612_FLAMES];
    _Alignas(32) pvr_sprite_txr_t flame_packets[DOTR_C612_FLAMES];
    int error;
} dotr_practice_c612_t;

int dotr_practice_c612_bind(dotr_practice_c612_materials_t *out,
                             const pvr_txr_surface_t *wave, const pvr_txr_surface_t *flames);
int dotr_practice_c612_begin(dotr_practice_c612_t *out, const dotr_practice_c612_materials_t *materials,
                              dotr_field_packet_buffer_t *span, float origin_x, float origin_y);
int dotr_practice_c612_finish(dotr_practice_c612_t *out, int invocation);

#endif
