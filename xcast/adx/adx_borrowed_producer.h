/* Copyright (C) 2026 Joseph Black */
#ifndef KOSDEC_ADX_BORROWED_PRODUCER_H
#define KOSDEC_ADX_BORROWED_PRODUCER_H

#include <kosdec/adx_player.h>

/* Private game-owner extension for a direct buffered ADX compatibility
 * title. Select in READY, after binding its compatibility collection.
 * Selection persists across checked STOP and same-title re-prime. */
int kosdec_adx_compat_player_use_borrowed_producer(struct kosdec_adx_player *);

/* Run one bounded batch over a nonblocking source. The owner serializes
 * the full batch with polling, control, STOP and source rebinding, and
 * retires the borrowed worker before STOP. Publication can be observed
 * after the owning game thread collects the batch's completion. */
enum kosdec_adx_status kosdec_adx_compat_player_produce_borrowed(
    struct kosdec_adx_player *);

#endif
