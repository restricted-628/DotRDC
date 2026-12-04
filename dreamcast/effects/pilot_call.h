#ifndef DOTR_DCO_PILOT_CALL_H
#define DOTR_DCO_PILOT_CALL_H

#include "dreamcast/effect_dco_call.h"

/* Explicit extension of the existing group-0 ABI for the fixed campaign
 * pair. The table is immutable resident storage, valid under the code loan. */
#define DOTR_DCO_PILOT_ABI UINT32_C(2)
typedef struct {
    dotr_effect_dco_call_t call;
    const uintptr_t *services;
} dotr_effect_pilot_call_t;

#if defined(__sh__)
_Static_assert(sizeof(dotr_effect_pilot_call_t) == 28, "campaign member ABI");
#endif

const uintptr_t *dotr_effect_pilot_services(uint32_t card);

#endif
