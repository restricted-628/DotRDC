#ifndef DOTR_BATTLE_FLARE_PVR_H
#define DOTR_BATTLE_FLARE_PVR_H

#include "dreamcast/battle_flare.h"
#include "practice_model_shot.h"

/* Scope one Afx04 invocation, then call dotr_flare_finish once. */
int dotr_practice_flare_begin(dotr_flare_capture_t *frame, dotr_flare_fan_t *fans,
                              size_t capacity, dotr_practice_shot_source_t *source);

/* Capture packet bytes only. The containing frame must resolve this exact
 * shot before any submission, then retain it through reader retirement. */
int dotr_practice_flare_record(const dotr_flare_capture_t *frame,
    dotr_practice_model_shot_t *shot, dotr_field_packet_buffer_t *out);

/* Additive (blend 2), opaque models only. RGB565 lacks coverage alpha.
 * Append at the original anchor only. Retry -EAGAIN without ticking the
 * module again. Output storage must be disjoint from the frame and shot.
 * Retire the shot after the last replay's sampling ticket is COMPLETE. */
int dotr_practice_flare_append(const dotr_flare_capture_t *frame,
    dotr_practice_model_shot_t *shot, const pvr_render_ticket_t *preceding,
    dotr_field_packet_buffer_t *out);

#endif
