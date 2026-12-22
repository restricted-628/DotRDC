#ifndef DOTR_GROUP_QUEUE_DC_H
#define DOTR_GROUP_QUEUE_DC_H

/* The game thread is the sole producer and consumer. Keep the active and
 * queue markers in the shared sound work area for movie/exit barriers.
 * Pending entries are numbers, never filenames or transfer addresses. */
#include "dreamcast/sound_state.h"
#ifdef DOTR_NATIVE_SOUND_STATE
#define BANK_ACTIVE (dotr_sound_state(g_SDValue)->bank_active)
#define BANK_SLOT (dotr_sound_state(g_SDValue)->bank_slot)
#else
#define BANK_ACTIVE g_SDValue[0x82c]
#define BANK_SLOT g_SDValue[0x82d]
#endif

static inline struct dotr_group_queue *group_queue(void) {
#ifdef DOTR_NATIVE_SOUND_STATE
    return &dotr_sound_state(g_SDValue)->banks;
#else
    return (struct dotr_group_queue *)((u8 *)g_SDValue + 0x20c4);
#endif
}

static inline int sound_groups_pending(void) {
    return g_SDValue && (BANK_ACTIVE || group_queue()->read != group_queue()->write);
}

int dotr_sfx_queue_group(unsigned slot, int group, unsigned member);
void dotr_sfx_service_groups(void);
#endif
