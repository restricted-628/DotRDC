#ifndef DOTR_VIEWER_WORLD_H
#define DOTR_VIEWER_WORLD_H

#include "viewer_room.h"
#include "dreamcast/viewer_entry.h"

/* The descriptor and its storage must outlive both display switches.
 * Outgoing deck close drains rendering, not the deck's game state, media
 * listener or shared scratch. Resume restores the renderer, not ModeInit. */
typedef struct dotr_viewer_host {
    int (*resume)(void);
    uint32_t (*medium)(void);
    dotr_model_verify_t verify;
    dotr_field_packet_buffer_t lists[3];
    dotr_practice_model_work_t *work;
    dotr_viewer_mode_t *mode;
    dotr_viewer_slot_t *slot;
    dotr_viewer_room_t *room;
    /* Optional owner of the scratch lent for this visit. */
    int (*retired)(void);
} dotr_viewer_host_t;

/* At a black transition, after mode_poll published the models. Retry
 * -EAGAIN while the outgoing renderer drains. On success the display owns
 * mode_close. The three disjoint, empty, 32-byte aligned packet arenas
 * and model workspace are borrowed until switch-out; only their used packet
 * prefixes are copied for replay. medium returns the current media epoch. */
int dotr_viewer_world_switch(dotr_viewer_mode_t *mode, uint32_t (*medium)(void),
                             const dotr_field_packet_buffer_t lists[3],
                             dotr_practice_model_work_t *work);
#endif
