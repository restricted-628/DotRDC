#ifndef DOTR_PRACTICE_C500_FLASH_H
#define DOTR_PRACTICE_C500_FLASH_H

#include "retained_field.h"
#include <sh4der_kos_overlay.h>

typedef struct {
    const sh4der_kos_overlay_t *materials;
    dotr_field_packet_buffer_t *span;
    float rect[4];
    size_t original_bytes, bytes;
    int error;
} dotr_practice_c500_flash_t;

/* Capture on the game thread while the verified member is invoked. The
 * caller supplies prepared materials, physical viewport bounds {l,t,r,b}
 * and the origin which maps GS pixels directly to that viewport. */
int dotr_practice_c500_flash_begin(dotr_practice_c500_flash_t *capture,
                                  const sh4der_kos_overlay_t *materials,
                                  dotr_field_packet_buffer_t *ordered,
                                  float origin_x, float origin_y, const float viewport[4]);
/* A failed overlay invocation or packet append leaves the span unpublished. */
int dotr_practice_c500_flash_finish(dotr_practice_c500_flash_t *capture, int invocation);

#endif
