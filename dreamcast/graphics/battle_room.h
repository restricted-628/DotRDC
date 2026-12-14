#ifndef DOTR_BATTLE_ROOM_H
#define DOTR_BATTLE_ROOM_H

#include "battle_fields.h"
#include "native_world.h"
#include "practice_actor_mesh.h"

/* Stable, zero-initialized subscene of the board renderer. The same renderer
 * owns both presentations; the duel and its actor registry stay installed. */
typedef struct {
    dotr_battle_fields_t fields;
    const dotr_native_world_renderer_t *renderer;
    uint32_t medium;
    unsigned stage, first_bank, banks;
    bool active, leaving;
} dotr_battle_room_t;

/* Zero initialize one per retained frame. Keep these exact owners even if the slot table
 * changes before the last replay retires. */
typedef struct dotr_battle_frame {
    dotr_battle_fields_t *fields;
    uint32_t lease;
    dotr_practice_actor_slot_t *owners[2];
    uint32_t actor_leases[2];
    const dotr_practice_actor_view_t *views[2];
    const dotr_practice_model_draw_t *actors[2];
} dotr_battle_frame_t;

/* Call under the authored fade. Pump the normal game queue between retries.
 * Reserve a contiguous palette span disjoint from the sampled actor banks.
 * Zero publishes the arena, before the game's SzBattle_Init and Entry calls. */
int dotr_battle_room_enter(dotr_battle_room_t *room, const dotr_native_world_renderer_t *renderer,
    unsigned stage, unsigned first_bank, unsigned banks, uint32_t medium, dotr_model_verify_t verify);
int dotr_battle_room_leave(dotr_battle_room_t *room);

/* Acquire before the stage clock. On success, pass fields/lease to field
 * capture and preview the held actor textures for reflection. Only the main
 * draw advances their clocks. Release after the last COMPLETE, or discard an
 * unsubmitted frame. If lease remains set after an error, retry release. */
int dotr_battle_frame_acquire(dotr_battle_room_t *room, uint32_t medium, dotr_battle_frame_t *frame);
int dotr_battle_frame_release(dotr_battle_frame_t *frame);

#endif
