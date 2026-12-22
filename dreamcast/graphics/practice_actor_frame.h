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
    /* A full battle already holds its two active generations for the
     * stage pass. Borrow those exact views; never reacquire by slot. */
    const struct dotr_battle_frame *battle;
    /* Only dereferenced during capture, under the battle's actor loans. */
    const dotr_practice_model_draw_t *sampled[2];
    dotr_practice_actor_slot_t *owner[DOTR_PRACTICE_ACTOR_COUNT];
    uint32_t lease[DOTR_PRACTICE_ACTOR_COUNT];
    dotr_practice_actor_layer_t layer[DOTR_PRACTICE_ACTOR_TINTS];
    /* For effects that require source order rather than tile depth sorting. */
    dotr_field_packet_buffer_t ordered;
    unsigned visited, count;
#ifdef DOTR_BOARD_SHADOWS
    float contacts[12][3]; /* Two sides, one leader and five units each. */
    unsigned contact_count;
#endif
    bool captured;
    /* Slot 30 on the campaign map only. A mixed fade is resolved after
     * the actor has emitted all of its lists, never per triangle. */
    bool map_leader;
    uint8_t mixed_fade;
} dotr_practice_actor_frame_t;

/* Read immutable texture bindings under the battle's existing frame loans.
 * Only the later authored unit draw advances the texture clock. */
int dotr_practice_actor_reflections(const struct dotr_battle_frame *battle,
    const dotr_practice_model_draw_t *out[2]);

/* Visit the authored board draw once. Route mixed actors to their material
 * lists and keep opaque filtered shapes in their own ranges for compositing.
 * On a captured error, the caller still retires the recorded asset leases.
 * Pass disjoint ranges with zero initial coverage extents. Adjacent
 * opaque/sorted/ordered/cutout storage and adjacent coverage ranges
 * must each belong to one allocation; their splits can move. */
int dotr_practice_actor_frame_capture(dotr_practice_actor_frame_t *frame,
    dotr_practice_actor_slot_t *const actors[DOTR_PRACTICE_ACTOR_COUNT],
    uint32_t medium, const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
    const uint8_t scene_fog[4], dotr_field_packet_buffer_t *opaque, dotr_field_packet_buffer_t *cutout,
    dotr_field_packet_buffer_t *sorted,
    const dotr_field_packet_buffer_t coverage[DOTR_PRACTICE_ACTOR_TINTS]);

/* Slot 31 is drawn under its temporary camera, outside the board walk. */
int dotr_actor_capture_rival(dotr_practice_actor_frame_t *frame, uint32_t medium,
    dotr_practice_model_work_t *work, uint8_t fog[4], dotr_field_packet_buffer_t *op,
    dotr_field_packet_buffer_t *pt, dotr_field_packet_buffer_t *tr);

/* Retire after every replay of the frame and its associated RTT are done.
 * Safe to retry an interrupted release without releasing a generation twice. */
int dotr_practice_actor_frame_retire(dotr_practice_actor_frame_t *frame);

#endif
