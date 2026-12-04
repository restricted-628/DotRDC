#ifndef DOTR_PRACTICE_ACTOR_GAME_H
#define DOTR_PRACTICE_ACTOR_GAME_H

#include "practice_actor_slot.h"
#include "dreamcast/practice_actor_game_bridge.h"

/* The authorized practice setup enrolls this pair before the model loads.
 * Poll on the regular game thread after servicing SzFile. Zero means both
 * real slots have verified assets, draw bindings and published game state. */
int dotr_practice_actor_game_begin(uint32_t medium, dotr_model_verify_t verify, const pvr_poly_cxt_t *base);
int dotr_practice_actor_game_poll(uint32_t medium);

/* Access only for the capture-bank caller. The slot asset lease then keeps
 * its native mesh and textures alive through render retirement. */
dotr_practice_actor_slot_t *dotr_practice_actor_game_draw_slot(int slot);

/* Stop the claim and retire both slots before PVR shutdown. */
int dotr_practice_actor_game_close(void);

#endif
