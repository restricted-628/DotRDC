#ifndef DOTR_VIEWER_ROOM_H
#define DOTR_VIEWER_ROOM_H

#include "viewer_slot.h"

typedef struct {
    struct dotr_viewer_room_state *state;
    uint32_t last_lease;
} dotr_viewer_room_t;

typedef struct {
    const dotr_practice_model_draw_t *const *models;
    uint32_t lease;
} dotr_viewer_room_view_t;

/* Zero initialize. Drive on the file owner thread outside the queue pump.
 * Release each room view after the corresponding slot 29 bank's last COMPLETE. */
int dotr_viewer_room_begin(dotr_viewer_room_t *room, uint32_t medium, dotr_model_verify_t verify);
int dotr_viewer_room_poll(dotr_viewer_room_t *room, uint32_t medium);
int dotr_viewer_room_acquire(dotr_viewer_room_t *room, uint32_t medium, dotr_viewer_room_view_t *view);
int dotr_viewer_room_release(dotr_viewer_room_t *room, uint32_t lease);
int dotr_viewer_room_close(dotr_viewer_room_t *room);

/* Once per admitted texture load, not per draw or replay. Paused loads
 * use the original base cell without consuming the counted cycle. */
int dotr_viewer_room_texture_load(dotr_viewer_room_t *room, unsigned slot, unsigned animation,
                                  int paused_or_stoned, unsigned *cell);
#endif
