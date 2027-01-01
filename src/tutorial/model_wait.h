#ifndef DOTR_TUTORIAL_MODEL_WAIT_H
#define DOTR_TUTORIAL_MODEL_WAIT_H

#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
#include "dreamcast/model_frame.h"
#include "dreamcast/practice_actor_game_bridge.h"

/* Each operand compares a standby result to zero. On Dreamcast every
 * named unit must see the request in this tick, even when the first one
 * is still hidden. Only use between these boolean model tests. */
#define TUTORIAL_WAIT_AND &

/* A missing mesh must not hold a card's script or another slot's request. */
static inline int tutorial_model_ready(int unit) {
    if (SzEffect_IsModelStandby2(unit))
        return 1;
    const Unit *target = (const Unit *)SzDuel_GetUnit(unit >> 8, unit & 255);
    if (target && dotr_practice_actor_omitted(target->modelId))
        return 1;
    if (target && target->slot >= 1 && target->slot <= 5)
        dotr_szmodel_request_board_actor(target->modelId);
    return 0;
}
#else
#define TUTORIAL_WAIT_AND &&
#define tutorial_model_ready SzEffect_IsModelStandby2
#endif

#endif
