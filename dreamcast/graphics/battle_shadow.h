#ifndef DOTR_BATTLE_SHADOW_H
#define DOTR_BATTLE_SHADOW_H
#include "battle_room.h"

typedef struct {
    pvr_txr_surface_t surface;
    pvr_render_ticket_t producer;
    dotr_field_packet_buffer_t mask[3];
    unsigned count;
    bool uncertain;
} dotr_battle_shadow_t;

int dotr_battle_shadow_record(dotr_battle_shadow_t *pass, const dotr_battle_frame_t *held,
    dotr_practice_model_work_t *work, dotr_scene_model_frame_t *display,
    const dotr_scene_model_frame_t *scratch);
int dotr_battle_shadow_resolve(dotr_battle_shadow_t *pass, const pvr_render_ticket_t *preceding);
int dotr_battle_shadow_close(dotr_battle_shadow_t *pass);
#endif
