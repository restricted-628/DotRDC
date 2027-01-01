#ifndef DOTR_GROUP_QUEUE_DC_H
#define DOTR_GROUP_QUEUE_DC_H

/* The game thread is the sole producer and consumer. Keep the active and
 * queue markers in the shared sound work area for movie/exit barriers.
 * Pending entries are numbers, never filenames or transfer addresses. */
#include "dreamcast/sound_state.h"
#define BANK_ACTIVE (dotr_sound_state(g_SDValue)->bank_active)
#define BANK_SLOT (dotr_sound_state(g_SDValue)->bank_slot)

static inline struct dotr_group_queue *group_queue(void) {
    return &dotr_sound_state(g_SDValue)->banks;
}

static inline int sound_groups_pending(void) {
    return g_SDValue && (BANK_ACTIVE || group_queue()->read != group_queue()->write);
}

int dotr_sfx_queue_group(unsigned slot, int group, unsigned member);
void dotr_sfx_service_groups(void);
#endif
