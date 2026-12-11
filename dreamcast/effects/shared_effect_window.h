#ifndef DOTR_SHARED_EFFECT_WINDOW_H
#define DOTR_SHARED_EFFECT_WINDOW_H

#include "resident_effect_owner.h"

/* Scene-thread only. The cache owns immutable verified package bytes (up
 * to 32 records / 1 MiB). Effect lifetime pins a cache record. Execution
 * exclusively owns the one P1 reservation for the duration of the call. */
int dotr_shared_effect_has(unsigned group, unsigned card);
int dotr_shared_effect_mount(void);
int dotr_shared_effect_prefetch(unsigned group, unsigned card);
void dotr_shared_effect_draw_scope(int entering);
int dotr_shared_effect_can_start(unsigned group, unsigned card);
int dotr_shared_effect_matches(const dotr_effect_image_t *image, unsigned group, unsigned card);
int dotr_shared_effect_close(void);

extern const dotr_effect_provider_t dotr_shared_effect_provider;
int dotr_shared_effect_call(void *, const dotr_effect_image_t *, void *, int32_t *);

#endif
