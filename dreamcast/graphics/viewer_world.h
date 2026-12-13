#ifndef DOTR_VIEWER_WORLD_H
#define DOTR_VIEWER_WORLD_H

#include "viewer_room.h"

/* At a black transition, after mode_poll published the models. Retry
 * -EAGAIN while the outgoing renderer drains. On success the display owns
 * mode_close. The three disjoint, empty, 32-byte aligned packet arenas
 * and model workspace are borrowed until switch-out; only their used packet
 * prefixes are copied for replay. medium returns the current media epoch. */
int dotr_viewer_world_switch(dotr_viewer_mode_t *mode, uint32_t (*medium)(void),
                             const dotr_field_packet_buffer_t lists[3],
                             dotr_practice_model_work_t *work);
#endif
