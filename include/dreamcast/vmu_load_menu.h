#ifndef DOTR_DREAMCAST_VMU_LOAD_MENU_H
#define DOTR_DREAMCAST_VMU_LOAD_MENU_H

#include "dreamcast/vmu_picker.h"

enum dotr_vmu_load_stage {
    DOTR_VMU_LOAD_CLOSED,
    DOTR_VMU_LOAD_NO_VMU,
    DOTR_VMU_LOAD_PICK_CARD,
    DOTR_VMU_LOAD_PICK_FILE,
    DOTR_VMU_LOAD_CHECKING,
    DOTR_VMU_LOAD_LOADING,
    DOTR_VMU_LOAD_COMPLETE,
    DOTR_VMU_LOAD_FAILED,
};

enum dotr_vmu_load_action {
    DOTR_VMU_LOAD_POLL,
    DOTR_VMU_LOAD_BEGIN,       /* Continue entered the ordinary load route. */
    DOTR_VMU_LOAD_SELECT_CARD,
    DOTR_VMU_LOAD_SELECT_FILE,
    DOTR_VMU_LOAD_BACK,
    DOTR_VMU_LOAD_PRESENTED,   /* The first Loading frame reached the display. */
    DOTR_VMU_LOAD_ACKNOWLEDGE, /* Dismiss No VMU or a terminal result. */
};

struct dotr_vmu_load_input {
    enum dotr_vmu_load_action action;
    uint32_t revision;          /* SELECT_CARD and SELECT_FILE only. */
    dotr_vmu_picker_key_t key;  /* From the same copied view as revision. */
};

struct dotr_vmu_load_output {
    enum dotr_vmu_load_stage stage;
    struct dotr_vmu_picker_view view;
};

/* Call once per ordinary Continue frame. A null input is POLL.
 * PRESENTED authorizes publishing the checked record. Until that edge,
 * BACK discards the load. Track the last displayed terminal stage when
 * dismissing it to CLOSED. */
void dotr_vmu_load_menu_frame(const struct dotr_vmu_load_input *input,
                             struct dotr_vmu_load_output *output);

/* Platform binding. The caller owns the DOTR_SAVE_BYTES scratch record
 * and supplies the game checksum validator and publishing callback. */
void dotr_vmu_load_step(const struct dotr_vmu_load_input *input,
                        struct dotr_vmu_load_output *output, uint8_t *record,
                        int (*verify)(uint8_t *), int (*restore)(const uint8_t *));

#endif
