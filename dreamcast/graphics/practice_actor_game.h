#ifndef DOTR_PRACTICE_ACTOR_GAME_H
#define DOTR_PRACTICE_ACTOR_GAME_H

#include "practice_actor_slot.h"
#include "practice_palette.h"
#include "dreamcast/practice_actor_game_bridge.h"

enum {
    DOTR_PRACTICE_ACTOR_COUNT = DOTR_ACTOR_SLOT_LIMIT - DOTR_ACTOR_FIRST_UNIT_SLOT + 1,
    DOTR_PRACTICE_LEADER_COUNT = DOTR_ACTOR_SLOT_LIMIT - DOTR_ACTOR_FIRST_LEADER_SLOT
};
extern const int dotr_practice_actor_slots[DOTR_PRACTICE_ACTOR_COUNT];

static inline unsigned dotr_practice_actor_index(int slot) {
    if(slot == DOTR_SUMMON_SLOT)
        return DOTR_PRACTICE_ACTOR_COUNT - 1;
    if(slot >= DOTR_ACTOR_FIRST_LEADER_SLOT && slot < DOTR_ACTOR_SLOT_LIMIT)
        return slot - DOTR_ACTOR_FIRST_LEADER_SLOT;
    if(slot >= DOTR_ACTOR_FIRST_UNIT_SLOT && slot < DOTR_ACTOR_FIRST_LEADER_SLOT)
        return DOTR_PRACTICE_LEADER_COUNT + slot - DOTR_ACTOR_FIRST_UNIT_SLOT;
    return DOTR_PRACTICE_ACTOR_COUNT;
}

/* The authorized practice setup enrolls the leaders before the model loads.
 * Poll on the regular game thread after servicing SzFile. Zero means both
 * real slots have verified assets, draw bindings and published game state. */
int dotr_practice_actor_game_begin(uint32_t medium, dotr_model_verify_t verify, const pvr_poly_cxt_t *base);
/* Exclusive alternative to the board. Arm before TkCamp_Init books slot
 * 30, then use the same poll, frame leases and close as the board. */
int dotr_campaign_leader_begin(uint32_t medium, dotr_model_verify_t verify, const pvr_poly_cxt_t *base);
int dotr_practice_actor_game_poll(uint32_t medium);
const dotr_practice_palette_t *dotr_practice_actor_game_palette(void);

/* Service ordinary units after their authored booking. Pending units leave
 * the previous display state live until the original standby can see them. */
int dotr_practice_actor_game_service(uint32_t medium);
/* A preview ticket can overlap an actor read on the same board. */
bool dotr_practice_actor_game_busy(void);
int dotr_practice_actor_game_motion(uint32_t medium, bool trails);

/* Access only for the capture-bank caller. The slot asset lease then keeps
 * its native mesh and textures alive through render retirement. */
dotr_practice_actor_slot_t *dotr_practice_actor_game_draw_slot(int slot);

/* Stop the claim and retire every claimed slot before PVR shutdown. */
int dotr_practice_actor_game_close(void);

#endif
