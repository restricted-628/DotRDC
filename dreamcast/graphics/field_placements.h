#ifndef DOTR_FIELD_PLACEMENTS_H
#define DOTR_FIELD_PLACEMENTS_H

#include <stddef.h>
#include <stdint.h>

/* Placement is world-space. The cursor and stage-layer producers retain
 * ownership of raised outlines, selection color and models outside the base. */
typedef struct {
    float position[4];
    int16_t height;
    uint8_t model_slot;
} dotr_field_placement_t;

typedef struct {
    dotr_field_placement_t placement;
    uint8_t rgba[4];
    uint8_t active;
} dotr_field_selection_t;

enum { DOTR_FIELD_CAPACITY = 49 };

/* Apply the original stage gains and board-color preamble. Return 1
 * when ready, 0 when hidden, or -1 when the highlighted stage needs its
 * separate composer. This performs no PVR work. */
int dotr_duel_prepare_retained_stage(void);

/* Snapshot the visible base terrain in the same model and cell order as the
 * normal stage draw. The batch holds at most 49 entries. The highlighted
 * variant must capture its overlays as well and is refused here. */
int dotr_duel_capture_base_field(dotr_field_placement_t *out, size_t capacity);

/* Apply the authored gains and both color stages, then capture the native
 * terrain inputs. If active, submit the selected tile first and its separate
 * tint; the base array excludes that cell. RGBA carries the original GS
 * opacity. Call once per game draw, before the after-stage mark snapshot. */
int dotr_duel_capture_practice_stage(dotr_field_placement_t *out, size_t capacity,
                                     dotr_field_selection_t *selection);

#endif
