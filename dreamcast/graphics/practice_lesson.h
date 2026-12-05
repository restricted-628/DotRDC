#ifndef DOTR_PRACTICE_LESSON_H
#define DOTR_PRACTICE_LESSON_H

#include "duel_window_icon.h"
#include "retained_field.h"
#include "dreamcast/practice_entry.h"

enum { DOTR_LESSON_PAGES = 4 };

typedef struct {
    pvr_txr_surface_t surfaces[DOTR_LESSON_PAGES];
    pvr_poly_hdr_t pages[DOTR_LESSON_PAGES], solid, invert, add;
    dotr_duel_icon_materials_t windows;
} dotr_practice_lesson_t;

int dotr_practice_lesson_open(dotr_practice_lesson_t *owner, const dotr_duel_window_view_t *windows);
int dotr_practice_lesson_append(const dotr_practice_lesson_t *owner,
                                const dotr_practice_after_t *frame, dotr_field_packet_buffer_t *ui);
void dotr_practice_lesson_close(dotr_practice_lesson_t *owner);

#endif
