#include "campaign_starter_draw.h"

#include <errno.h>
#include <string.h>

int dotr_campaign_starter_bind(dotr_campaign_starter_binding_t out[DOTR_STARTER_CARDS],
                                const pvr_txr_surface_t *const faces[DOTR_STARTER_CARDS],
                                const uint16_t rows_by_slot[DOTR_STARTER_CARDS]) {
    if (!out || !faces || !rows_by_slot)
        return -EINVAL;
    dotr_campaign_starter_binding_t next[DOTR_STARTER_CARDS];
    for (unsigned slot = 0; slot < DOTR_STARTER_CARDS; ++slot) {
        if (rows_by_slot[slot] >= 871)
            return -EBADMSG;
        const int status = dotr_duel_card_bind(&next[slot].texture, faces[slot], true,
                                              PVR_LIST_TR_POLY, false);
        if (status < 0)
            return status;
        next[slot].row = rows_by_slot[slot];
    }
    memcpy(out, next, sizeof(next));
    return 0;
}

int dotr_campaign_starter_append(const dotr_campaign_starter_frame_t *frame,
                                  const dotr_campaign_starter_binding_t by_slot[DOTR_STARTER_CARDS],
                                  dotr_field_packet_buffer_t *ordered) {
    if (!frame || !by_slot || !ordered || !ordered->packets ||
        ordered->bytes > ordered->capacity || (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    if (!frame->count)
        return 0;
    if (frame->count != DOTR_STARTER_CARDS)
        return -EBADMSG;
    size_t written = ordered->bytes;
    for (unsigned i = 0; i < DOTR_STARTER_CARDS; ++i) {
        const unsigned slot = frame->slots[i];
        if (slot >= DOTR_STARTER_CARDS || by_slot[slot].row != frame->rows[i])
            return -ESTALE;
        const int status = dotr_duel_card_append(&frame->draws[i], &by_slot[slot].texture,
                                                ordered->packets, ordered->capacity, &written);
        if (status < 0)
            return status;
    }
    ordered->bytes = written;
    return 0;
}
