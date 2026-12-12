#ifndef DOTR_GROUP_QUEUE_DC_H
#define DOTR_GROUP_QUEUE_DC_H

/* The game thread is the sole producer and consumer. Keep the active and
 * queue markers in the shared sound work area for movie/exit barriers.
 * Pending entries are numbers, never filenames or transfer addresses. */
struct dotr_group_request {
    unsigned slot;
    int group;
    unsigned member;
};

struct dotr_group_queue {
    u8 write, read;
    struct dotr_group_request entries[8];
};

_Static_assert(sizeof(struct dotr_group_queue) <= 4 + 8 * 32, "sound queue workspace");

static inline struct dotr_group_queue *group_queue(void) {
    return (struct dotr_group_queue *)((u8 *)g_SDValue + 0x20c4);
}

static inline int sound_groups_pending(void) {
    return g_SDValue && (g_SDValue[0x82c] || group_queue()->read != group_queue()->write);
}

int dotr_sfx_queue_group(unsigned slot, int group, unsigned member);
void dotr_sfx_service_groups(void);
#endif
