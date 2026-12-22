#ifndef DOTR_DREAMCAST_VMU_SAVE_MENU_H
#define DOTR_DREAMCAST_VMU_SAVE_MENU_H

#include "dreamcast/vmu_picker.h"

enum dotr_vmu_save_stage {
    DOTR_VMU_SAVE_CLOSED,
    DOTR_VMU_SAVE_NO_VMU,
    DOTR_VMU_SAVE_PICK_CARD,
    DOTR_VMU_SAVE_PICK_FILE,
    DOTR_VMU_SAVE_CHECKING,
    DOTR_VMU_SAVE_OVERWRITE,
    DOTR_VMU_SAVE_NO_SPACE,
    DOTR_VMU_SAVE_SAVING,
    DOTR_VMU_SAVE_COMPLETE,
    DOTR_VMU_SAVE_FAILED,
};

enum dotr_vmu_save_action {
    DOTR_VMU_SAVE_POLL,
    DOTR_VMU_SAVE_BEGIN,       /* The ordinary Save? prompt accepted Yes. */
    DOTR_VMU_SAVE_SELECT_CARD,
    DOTR_VMU_SAVE_SELECT_FILE,
    DOTR_VMU_SAVE_OVERWRITE_YES,
    DOTR_VMU_SAVE_BACK,
    DOTR_VMU_SAVE_PRESENTED,   /* The first Saving frame reached the display. */
    DOTR_VMU_SAVE_ACKNOWLEDGE, /* Dismiss a terminal result. */
};

struct dotr_vmu_save_input {
    enum dotr_vmu_save_action action;
    uint32_t revision;          /* SELECT_CARD and SELECT_FILE only. */
    dotr_vmu_picker_key_t key;  /* From the same copied view as revision. */
};

struct dotr_vmu_save_output {
    enum dotr_vmu_save_stage stage;
    struct dotr_vmu_picker_view view;
};

/* Call once per game frame on the ordinary interactive Save route.
 * A null input is POLL. Input is an edge, including PRESENTED.
 * SAVING owns the package and request until the result stage. */
void dotr_vmu_save_menu_frame(const struct dotr_vmu_save_input *input,
                             struct dotr_vmu_save_output *output);

/* Platform binding used by the menu adapter. Both scratch records have
 * DOTR_SAVE_BYTES bytes and belong to the ordinary save job. */
void dotr_vmu_save_step(const struct dotr_vmu_save_input *input,
                        struct dotr_vmu_save_output *output, uint8_t *record,
                        uint8_t *old, int (*capture)(uint8_t *),
                        int (*verify)(uint8_t *));

#endif
