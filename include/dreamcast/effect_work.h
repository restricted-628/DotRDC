#ifndef DOTR_DC_EFFECT_WORK_H
#define DOTR_DC_EFFECT_WORK_H
#ifdef DOTR_DREAMCAST_MODULE
/* In recovered overlay sources this spelling is used only for the
 * temporary output of the two projectors. Enforced by the member build. */
#include "dreamcast/overlay_projection_work.h"
#define SCRATCHPAD_ADDR ((unsigned int)dotr_overlay_projection_work)
#else
/* CPU-side workspace only; this symbol does not emulate an EE DMA endpoint. */
extern unsigned char dotr_effect_scratchpad[0x4000];
#define SCRATCHPAD_ADDR ((unsigned int)dotr_effect_scratchpad)
#endif
#endif
