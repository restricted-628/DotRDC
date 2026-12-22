#ifndef DOTR_PRACTICE_FIELD_MARKS_H
#define DOTR_PRACTICE_FIELD_MARKS_H

#include <dc/pvr.h>
#include "dreamcast/model_view.h"

typedef struct {
    pvr_poly_hdr_t mix;
    pvr_poly_hdr_t add;
    pvr_poly_hdr_t invert;
    pvr_poly_hdr_t replace;
} dotr_practice_mark_materials_t;

void dotr_practice_mark_materials(dotr_practice_mark_materials_t *out);

/* Append the marks to the ordered field span with the stage depth retained.
 * Call after the game's map color update. On refusal written is unchanged.
 * No device submission or texture residency is needed. */
int dotr_practice_append_field_marks(const dotr_practice_mark_materials_t *materials,
                                     const dotr_model_view_t *view, void *packets,
                                     size_t capacity, size_t *written);

#endif
