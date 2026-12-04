#include <errno.h>
#include "dreamcast/effect_dco_call.h"
#ifdef DOTR_DCO_PILOT_MEMBER
#include "pilot_call.h"
const uintptr_t *dotr_dco_pilot_services;
#endif

#if !defined(DOTR_DCO_CARD) || !defined(DOTR_DCO_PLAY)
#error "Select an exact generated group-0 effect entry"
#endif

extern int32_t DOTR_DCO_PLAY(void *work, int32_t mode);

int dotr_effect_dco_entry(void *context) {
    dotr_effect_dco_call_t *call = context;
    if (!call ||
#ifdef DOTR_DCO_PILOT_MEMBER
        call->abi != DOTR_DCO_PILOT_ABI ||
#else
        call->abi != DOTR_EFFECT_DCO_ABI ||
#endif
        call->card != DOTR_DCO_CARD || !call->work ||
        call->work_bytes != DOTR_EFFECT_DCO_WORK_BYTES ||
        ((uintptr_t)call->work & 31U))
        return -EINVAL;

#ifdef DOTR_DCO_PILOT_MEMBER
    const dotr_effect_pilot_call_t *pilot = context;
    if (!pilot->services || ((uintptr_t)pilot->services & 3U) ||
        (dotr_dco_pilot_services && dotr_dco_pilot_services != pilot->services))
        return -EINVAL;
    dotr_dco_pilot_services = pilot->services;
#endif
    call->game_result = DOTR_DCO_PLAY(call->work, call->mode);
    return 0;
}
