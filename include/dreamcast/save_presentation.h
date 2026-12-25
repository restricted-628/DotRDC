#ifndef DOTR_SAVE_PRESENTATION_H
#define DOTR_SAVE_PRESENTATION_H

#include <stdbool.h>
#include "dreamcast/card_popup.h"
#include "dreamcast/vmu_picker.h"

typedef struct {
    dotr_card_popups_t popups;
    struct dotr_vmu_picker_view picker;
    int focus;
    unsigned sequence;
    bool pick;
    bool progress;
    bool campaign_save;
} dotr_vmu_layer_t;

/* Capture only the active ordinary VMU menu. The frame owns the copied view. */
int dotr_game_vmu_layer(dotr_vmu_layer_t *layer);
int dotr_native_vmu_record(const dotr_vmu_layer_t *layer, unsigned tick);

/* A matching Saving or Loading bank reached DISPLAYED. The game delivers the edge at
 * the next Act tick, outside the renderer and only once per operation. */
void dotr_game_vmu_presented(unsigned sequence);

#endif
