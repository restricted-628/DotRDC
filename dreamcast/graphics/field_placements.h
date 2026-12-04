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

enum { DOTR_FIELD_CAPACITY = 49 };

/* Apply the original stage gains before sampling slot draw state. Return 1
 * when ready, 0 when hidden, or -1 when the highlighted stage needs its
 * separate composer. This performs no PVR work. */
int dotr_duel_prepare_retained_stage(void);

/* Snapshot the visible base terrain in the same model and cell order as the
 * normal stage draw. The batch holds at most 49 entries. The highlighted
 * variant must capture its overlays as well and is refused here. */
int dotr_duel_capture_base_field(dotr_field_placement_t *out, size_t capacity);

#endif
