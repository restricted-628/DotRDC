/* Copyright (C) 2026 Joseph Black */
#ifndef DOTR_BGM_WORKERS_H
#define DOTR_BGM_WORKERS_H

#include "media_executor.h"

/* Stack storage is owned by the BGM adapter and loaned for the executor's
 * lifetime. Initialization and detachment run on the game thread. */
struct dotr_media_stack dotr_bgm_media_stack(void);
int dotr_bgm_set_media_executor(struct dotr_media_executor *executor);

#endif
