#ifndef DOTR_FIELD_MARKS_H
#define DOTR_FIELD_MARKS_H

#include "field_placements.h"

enum {
    DOTR_DUEL_MARK_HIGHLIGHT,
    DOTR_DUEL_MARK_BORDER,
    DOTR_DUEL_MARK_CAPACITY = 2 * DOTR_FIELD_CAPACITY,
};

typedef struct {
    float position[3];
    uint8_t rgba[4];
    uint8_t alpha_mode;
    uint8_t kind;
} dotr_duel_mark_t;

/* Snapshot after the authored stage preamble and mode draw. Record order
 * is row-major, with each cell's highlight before its border. Colors keep
 * the source's 8-bit products and alpha selector. The highlight is a
 * square fan with half extent 24. The border has three inset outlines
 * starting at the same extent and decreasing by 0.2 each time. */
int dotr_duel_capture_field_marks(dotr_duel_mark_t *out, size_t capacity);

#endif
