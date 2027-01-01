#ifndef DOTR_BGM_CHECKPOINT_H
#define DOTR_BGM_CHECKPOINT_H

#include "dreamcast/bgm.h"
extern int *g_SDValue;

/* Cold loads use elapsed time since actual output service. This is a
 * game-thread checkpoint only. It never advances a cue or game tick. */
void dotr_bgm_refill_loading(int *work);

#endif
