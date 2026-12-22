#ifndef DOTR_DREAMCAST_SOUND_WORK_H
#define DOTR_DREAMCAST_SOUND_WORK_H

#include "sound_state.h"

/* Native ADX and SFX supply their own transfer storage. Keep an aligned
 * address for g_SDBuffer, which the inherited sound code checks for readiness. */
#ifdef DOTR_NATIVE_SOUND_STATE
#define DOTR_SD_CONTROL_BYTES ((sizeof(dotr_sound_state_t) + 31u) & ~31u)
#define DOTR_SD_WORK_BYTES (DOTR_SD_CONTROL_BYTES + 32)
#else
#define DOTR_SD_CONTROL_BYTES 0x2a80
/* The last legacy LPCM transfer ends at g_SDBuffer + 0x1a1800. */
#define DOTR_SD_WORK_BYTES (DOTR_SD_CONTROL_BYTES + 0x181800 + 0x20000)
#endif

extern unsigned char dotr_sd_work[DOTR_SD_WORK_BYTES];

#endif
