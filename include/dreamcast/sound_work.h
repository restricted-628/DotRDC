#ifndef DOTR_DREAMCAST_SOUND_WORK_H
#define DOTR_DREAMCAST_SOUND_WORK_H

#define DOTR_SD_CONTROL_BYTES 0x2a80

/* Native ADX and SFX supply their own transfer storage. Keep an aligned
 * address for g_SDBuffer, which the inherited sound code checks for readiness. */
#if defined(DOTR_DC_ADX_BGM) && defined(DOTR_DC_SFX_BANKS) && defined(DOTR_DC_SFX_VOICES)
#define DOTR_SD_WORK_BYTES (DOTR_SD_CONTROL_BYTES + 32)
#else
/* The last legacy LPCM transfer ends at g_SDBuffer + 0x1a1800. */
#define DOTR_SD_WORK_BYTES (DOTR_SD_CONTROL_BYTES + 0x181800 + 0x20000)
#endif

extern unsigned char dotr_sd_work[DOTR_SD_WORK_BYTES];

#endif
