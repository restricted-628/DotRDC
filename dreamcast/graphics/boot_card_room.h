#ifndef DOTR_BOOT_CARD_ROOM_H
#define DOTR_BOOT_CARD_ROOM_H

#include <dc/pvr.h>
#include "dreamcast/card_popup.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/save_presentation.h"

typedef struct {
    dotr_vmu_layer_t layer;
    unsigned tick, fade_count;
    dotr_fade_color_t fades[2];
} dotr_boot_layer_t;

int dotr_boot_card_present(const dotr_boot_layer_t *layer, pvr_render_ticket_t *ticket);
int dotr_boot_card_retire(void);
int dotr_boot_card_close(void);

#endif
