#ifndef DOTR_SHARED_EFFECT_WINDOW_H
#define DOTR_SHARED_EFFECT_WINDOW_H

#include "resident_effect_owner.h"

/* Scene-thread only. The cache owns immutable verified package bytes (up
 * to 32 records / 1 MiB). Effect lifetime pins a cache record. Execution
 * exclusively owns the one P1 reservation for the duration of the call. */
int dotr_shared_effect_has(unsigned group, unsigned card);
int dotr_shared_effect_mount(void);
/* Fixed package misses use the game file queue. The queue owns its sector
 * buffer; publication copies the logical bytes before the callback returns. */
typedef struct {
    const char *path;
    unsigned file_bytes, offset, bytes;
} dotr_effect_range_t;
int dotr_shared_effect_range(unsigned group, unsigned card, dotr_effect_range_t *range);
int dotr_shared_effect_publish(unsigned group, unsigned card, const void *data,
                               unsigned offset, unsigned bytes);
/* Best-effort paired prefetch. One while a DMA still owns memory, zero
 * when retired or unavailable. Normal demand admission remains authoritative. */
int dotr_shared_clash_step(void);
int dotr_shared_clash_drain(void);
void dotr_shared_effect_draw_scope(int entering);
int dotr_shared_effect_can_start(unsigned group, unsigned card);
int dotr_shared_effect_matches(const dotr_effect_image_t *image, unsigned group, unsigned card);
int dotr_shared_effect_close(void);

extern const dotr_effect_provider_t dotr_shared_effect_provider;
int dotr_shared_effect_call(void *, const dotr_effect_image_t *, void *, int32_t *);

#endif
