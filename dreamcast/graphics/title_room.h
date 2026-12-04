#ifndef DOTR_TITLE_ROOM_H
#define DOTR_TITLE_ROOM_H
#include "title_draw.h"
#include "title_rose_layers.h"
#include "dreamcast/native_scene.h"

typedef struct {
    dotr_title_state_t title;
    dotr_rose_frame_t roses;
    unsigned fade_count;
    dotr_fade_color_t fades[2];
} dotr_title_layer_t;

int dotr_title_room_present(const dotr_title_layer_t *layer,pvr_render_ticket_t *ticket);
int dotr_title_room_retire(void);
int dotr_title_room_close(void);
#endif
