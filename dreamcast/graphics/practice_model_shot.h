#ifndef DOTR_PRACTICE_MODEL_SHOT_H
#define DOTR_PRACTICE_MODEL_SHOT_H

#include "dreamcast/model_shot.h"
#include "practice_selection_tint.h"

/* One zero-initialized target per retained shot, not per effect slot. */
typedef struct {
    dotr_practice_tint_t image;
    dotr_model_shot_key_t key;
} dotr_practice_model_shot_t;

/* The bank lends the already selected (including animated material) draw
 * and coverage through retirement. Projection scratch is only borrowed
 * inside record. Color scratch is reusable after RTT submission. */
typedef struct {
    dotr_practice_model_shot_t *shot;
    const dotr_practice_model_draw_t *model;
    dotr_practice_model_work_t *work;
    dotr_field_packet_buffer_t coverage, color;
    bool compact;
} dotr_practice_shot_source_t;

/* dotr_model_shot_sink_t.record for a single opaque Compact model. */
int dotr_practice_shot_record(void *context, const dotr_model_shot_key_t *key);

/* Resolve the overlay's copied fields before sampling. Retry -EAGAIN with
 * the same bank. Zero means clipped, one means COMPLETE. RGB565 has no
 * coverage alpha: outside the silhouette only additive sampling is valid
 * (the background is black). Never sample the unused target padding.
 * Logical texture coordinates subtract (x, y - 16) before normalization. */
int dotr_practice_shot_resolve(dotr_practice_model_shot_t *shot, const void *word,
    const void *bits, const pvr_render_ticket_t *preceding, const dotr_practice_tint_t **image);

/* Only after last replay and matching display COMPLETE. A refused retire
 * keeps the target and the bank's source loans. */
int dotr_practice_shot_retire(dotr_practice_model_shot_t *shot, bool close);

#endif
