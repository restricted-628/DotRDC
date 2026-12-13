#ifndef DOTR_PRACTICE_ACTOR_FRAME_H
#define DOTR_PRACTICE_ACTOR_FRAME_H

#include "dreamcast/duel_unit_draw.h"
#include "practice_actor_mesh.h"
#include "practice_actor_game.h"

enum { DOTR_PRACTICE_ACTOR_TINTS = 2 };

typedef struct dotr_practice_actor_layer {
    dotr_field_packet_buffer_t coverage;
    dotr_duel_unit_filter_t filter;
    uint8_t fog_rgba[4];
    uint32_t depth;
} dotr_practice_actor_layer_t;

typedef struct {
    dotr_practice_actor_slot_t *owner[DOTR_PRACTICE_ACTOR_COUNT];
    uint32_t lease[DOTR_PRACTICE_ACTOR_COUNT];
    dotr_practice_actor_layer_t layer[DOTR_PRACTICE_ACTOR_TINTS];
    unsigned visited, count;
    bool captured;
} dotr_practice_actor_frame_t;

/* Visit the authored board draw once. Route mixed actors to their material
 * lists and keep opaque filtered shapes in their own ranges for compositing.
 * On a captured error, the caller still retires the recorded asset leases.
 * Pass disjoint ranges with zero initial coverage extents. */
int dotr_practice_actor_frame_capture(dotr_practice_actor_frame_t *frame,
    dotr_practice_actor_slot_t *const actors[DOTR_PRACTICE_ACTOR_COUNT],
    uint32_t medium, const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
    const uint8_t scene_fog[4], dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout,
    dotr_field_packet_buffer_t *sorted,
    const dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS]);

/* Retire after every replay of the frame and its associated RTT are done.
 * Safe to retry an interrupted release without releasing a generation twice. */
int dotr_practice_actor_frame_retire(dotr_practice_actor_frame_t *frame);

#endif
