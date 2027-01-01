/* Sound driver: sound-effect group transfers. */

#include "common.h"
#include "dreamcast/sfx_device.h"
extern void dotr_sfx_group_failed(s32 slot);

#include "group_queue_dc.h"

int dotr_sfx_queue_group(unsigned slot, int group, unsigned member) {
    if (!g_SDValue || !(g_SDValue[1] & 4) || !(g_SDValue[0] & 1)) return 0;
    if (slot >= 4 || member >= 683 || (slot < 2 && (group || member))) return 0;
    struct dotr_group_queue *q = group_queue();
    unsigned next = (q->write + 1) & 7;
    if (next == q->read) return 0;
    q->entries[q->write] = (struct dotr_group_request){slot, group, member};
    q->write = next;
    return 1;
}

static void finish_native_group(unsigned slot, int ok) {
    if (!ok) {
        /* Only the last request for a slot owns its optimistic cache. */
        const struct dotr_group_queue *q = group_queue();
        unsigned i = q->read;
        while (i != q->write && q->entries[i].slot != slot) i = (i + 1) & 7;
        if (i == q->write) dotr_sfx_group_failed(slot);
    }
    BANK_ACTIVE = 0;
    g_SDValue[0] &= ~0x4000;
}

void dotr_sfx_service_groups(void) {
    if (!g_SDValue || !(g_SDValue[1] & 4)) return;
    if (BANK_ACTIVE) {
        int result = dotr_sfx_device_poll();
        if (result) finish_native_group(BANK_SLOT, result > 0);
        return;
    }
    struct dotr_group_queue *q = group_queue();
    if (q->read == q->write) return;
    struct dotr_group_request r = q->entries[q->read];
    q->read = (q->read + 1) & 7;
    BANK_SLOT = r.slot;
    g_SDValue[0] |= 0x4000;
    BANK_ACTIVE = 1;
    if (!dotr_sfx_device_begin(r.slot, r.group, r.member)) finish_native_group(r.slot, 0);
}

/* Empties the transfer queue. */
void SD_ClearXferQueue(void) {
    group_queue()->read = group_queue()->write = 0;
}
