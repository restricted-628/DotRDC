#ifndef DOTR_DREAMCAST_EFFECT_DCO_CALL_H
#define DOTR_DREAMCAST_EFFECT_DCO_CALL_H

#include <stdint.h>

/* Resident context for the group-0 fixed members. The game owns work and
 * holds the matching executable token across any member-private callbacks. */
#define DOTR_EFFECT_DCO_ABI UINT32_C(1)
#define DOTR_EFFECT_DCO_WORK_BYTES UINT32_C(0x8000)

typedef struct dotr_effect_dco_call {
    uint32_t abi;
    uint32_t card;
    void *work;
    uint32_t work_bytes;
    int32_t mode;
    int32_t game_result;
} dotr_effect_dco_call_t;

#if defined(__sh__)
_Static_assert(sizeof(dotr_effect_dco_call_t) == 24, "DCo@ group-0 call ABI");
#endif

/* DCo@ entry convention: zero is successful delivery; game_result is valid
 * only on zero. The game's values (including 2 and 8) are not loader status. */
int dotr_effect_dco_entry(void *context);

#endif
