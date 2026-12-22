#ifndef DOTR_BATTLE_WORLD_H
#define DOTR_BATTLE_WORLD_H

#include "practice_world_frame.h"
#include "battle_room.h"
#include "battle_sea_pass.h"
#include "battle_shadow.h"

/* One stable object for each retained presentation. No second board clock
 * or actor registry. Offscreen packets retire before actor coverage starts. */
typedef struct dotr_battle_world {
    dotr_battle_frame_t held;
    dotr_scene_model_frame_t display;
    dotr_field_packet_buffer_t sorted;
    union {
        dotr_sea_pass_t sea;
        dotr_battle_shadow_t shadow;
    } pass;
    pvr_render_ticket_t reader;
    size_t borrowed;
    unsigned colors;
    bool sea, recorded, ready, uncertain;
    int failure;
} dotr_battle_world_t;

int dotr_battle_world_prepare(dotr_battle_world_t *bank, dotr_battle_room_t *room,
    const dotr_practice_frame_sources_t *sources, const dotr_practice_frame_buffers_t *buffers,
    const pvr_render_ticket_t *previous, unsigned *ticks);
int dotr_battle_world_activate(const dotr_battle_world_t *bank, const dotr_practice_hud_frame_t *hud);
int dotr_battle_world_submitted(dotr_battle_world_t *bank, int status, const pvr_render_ticket_t *ticket);
int dotr_battle_world_retire(dotr_battle_world_t *bank);
#endif
