#ifndef DOTR_DUEL_UNIT_DRAW_H
#define DOTR_DUEL_UNIT_DRAW_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t overlay_rgb[3], overlay_raw_alpha, overlay_alpha, overlay_mode;
    uint8_t composite_rgba[4], composite_mode;
} dotr_duel_unit_filter_t;

/* Sample within the synchronous unit draw callback while its temporary
 * filter is still installed. A nonzero overlay mode and raw alpha select
 * filtering even if overlay_alpha rounds to zero. Opaque actors use the
 * offscreen route; mixed actors retain per-fragment coverage. */
bool dotr_szmodel_capture_unit_filter(int slot, dotr_duel_unit_filter_t *out);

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
