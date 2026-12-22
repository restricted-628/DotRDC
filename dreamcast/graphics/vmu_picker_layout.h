#ifndef DOTR_VMU_PICKER_LAYOUT_H
#define DOTR_VMU_PICKER_LAYOUT_H

#include "dreamcast/vmu_picker.h"

enum {
    DOTR_VMU_PICKER_RECTS = 5, DOTR_VMU_PICKER_LABELS = 28,
    DOTR_VMU_PICKER_FRAMES = 4,
    DOTR_VMU_PICKER_ICON_SIZE = 64
};

typedef struct {
    int x, y, w, h;
    uint32_t argb;
} dotr_picker_rect_t;

typedef struct {
    int x, y;
    char text[25];
} dotr_picker_label_t;

typedef struct { int x, y; } dotr_picker_icon_t;

typedef struct {
    unsigned frame_count, rect_count, label_count, icon_count;
    dotr_picker_rect_t frames[DOTR_VMU_PICKER_FRAMES];
    dotr_picker_rect_t rects[DOTR_VMU_PICKER_RECTS];
    dotr_picker_label_t labels[DOTR_VMU_PICKER_LABELS];
    dotr_picker_icon_t icons[DOTR_VMU_PICKER_MAX_ROWS];
} dotr_vmu_picker_layout_t;

/* Resolve a visible file slot against the same snapshot used for display.
 * Pass its nonzero key and the original view revision to the game owner. */
dotr_vmu_picker_key_t dotr_vmu_picker_slot_key(const struct dotr_vmu_picker_view *view,
                                              unsigned slot);

/* focus_row is -1 while choosing a VMU, otherwise a visible zero-based row. */
int dotr_vmu_picker_layout(dotr_vmu_picker_layout_t *out,
                            const struct dotr_vmu_picker_view *view, int focus_row);

#endif
