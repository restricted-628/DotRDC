#ifndef DOTR_DUEL_UNIT_DRAW_H
#define DOTR_DUEL_UNIT_DRAW_H

#include <stdint.h>

/* Consume one authored model invocation while its current filter remains
 * active. Optional overrides borrow three components for this call.
 * Return zero on capture or a negative errno to stop frame preparation. */
typedef int (*dotr_duel_unit_draw_t)(void *context, unsigned slot,
                                     const float position[3], const int rotation[3],
                                     uint32_t flags);

/* Call once at the original board-unit layer on the scene thread. This
 * carries the original animation and facing updates. Record a private
 * snapshot; retries reuse it without doing these updates again. */
int dotr_duel_capture_units(dotr_duel_unit_draw_t draw, void *context);

#endif
