#include "practice_card_frame.h"
#include "effect_packet_move.h"

#include <errno.h>
#include <dc/pvr.h>
#include <string.h>

extern int64_t SzGame_GetMode(int which);
extern int SzModel_GetDrawFlag(int slot);

enum { CARD_ANCHORS, CARD_REQUESTS, CARD_BASES, CARD_SELECTED, CARD_HAND, CARD_JOIN, CARD_POPUP, CARD_DONE };

static int select_rows(dotr_gallery_cache_t *gallery, bool field, const dotr_duel_card_draw_t *draws,
                        unsigned count, uint16_t *rows) {
    for(unsigned i = 0; i < count; ++i) {
        const dotr_duel_card_material_t *card = &draws[i].material;
        if(card->large && !field)
            return -ENOTSUP;
        rows[i] = card->picture;
        if(card->face != DOTR_CARD_FACE || card->alternate_picture == card->picture ||
           card->alternate_picture >= DOTR_GALLERY_ROWS)
            continue;
        dotr_gallery_row_t alternate;
        int status = dotr_gallery_acquire(gallery, card->alternate_picture, &alternate);
        if(status == -EAGAIN)
            continue;
        if(status < 0)
            return status;
        status = dotr_gallery_release(gallery, alternate.ticket);
        if(status < 0)
            return status;
        rows[i] = card->alternate_picture;
    }
    return 0;
}

int dotr_practice_cards_capture(dotr_practice_card_frame_t *frame, dotr_practice_card_bank_t *bank,
                                dotr_duel_hand_media_t *media, const dotr_duel_leader_material_t *bases,
                                const dotr_model_view_t *view, uint32_t medium, uint32_t back_generation,
                                void *packets, size_t capacity, size_t used) {
    if(!frame || !bank || !media || !view || !medium || !packets || used > capacity ||
       (((uintptr_t)packets | used) & 31u) || !media->pictures || !media->pictures->cache)
        return -EINVAL;
    if(frame->bank || bank->media || bank->count || media->active || media->closing)
        return -EBUSY;
    if(medium != media->medium)
        return -ESTALE;

    if(frame->anchors.count > DOTR_EFFECT_CARD_COUNT ||
       (frame->anchors.count && (frame->anchors.offset > used || (frame->anchors.offset & 31u))))
        return -EINVAL;
    const int rules = dotr_rule_cards_snapshot(frame->requests);
    if(rules < 0)
        return rules;
    frame->requests_count = (unsigned)rules;
    frame->leaders.count = frame->leaders.selected.count = frame->hand.count = 0;
    frame->phase = CARD_DONE;
    if((uint64_t)SzGame_GetMode(1) < 2u && SzModel_GetDrawFlag(0)) {
        unsigned requested = 0;
        int status = dotr_duel_capture_card_requests(frame->requests + rules, DOTR_CARD_REQUEST_COUNT,
                                                    &requested);
        frame->requests_count += requested;
        if(!status)
            status = dotr_duel_capture_leader_layer(&frame->leaders);
        if(!status)
            status = dotr_duel_capture_hand_draw(&frame->hand);
        if(status < 0)
            return status;
        if(frame->leaders.count && !bases)
            return -ENODATA;

        /* Match native picture readiness at this draw boundary. An
         * alternate admitted after a retry affects the next capture. */
        dotr_gallery_cache_t *gallery = media->pictures->cache;
        if(frame->leaders.selected.count)
            status = select_rows(gallery, media->field.open, &frame->leaders.selected, 1, &frame->selected_row);
        if(!status)
            status = select_rows(gallery, false, frame->hand.cards, frame->hand.count, frame->hand_rows);
        if(status < 0)
            return status;
        frame->phase = CARD_REQUESTS;
    }

    if(frame->requests_count) {
        int status = select_rows(media->pictures->cache, media->field.open,
                                 frame->requests, frame->requests_count, frame->request_rows);
        if(status < 0)
            return status;
        frame->phase = CARD_REQUESTS;
    }

    frame->next_anchor = 0;
    frame->anchor_start = used;
    if(frame->anchors.count) {
        int status = select_rows(media->pictures->cache, media->field.open,
                                 frame->anchors.cards, frame->anchors.count, frame->anchor_rows);
        if(status < 0)
            return status;
        frame->phase = CARD_ANCHORS;
    }

    frame->view = *view;
    frame->bases = bases;
    frame->medium = medium;
    frame->back_generation = back_generation;
    frame->packets = packets;
    frame->used = used;
    frame->capacity = capacity;
    frame->next_request = frame->pending_count = 0;
    frame->failure = 0;
    frame->popup_bytes = frame->popup_count = 0;
    frame->join_count = 0;
    frame->join_output = NULL;
    bank->media = media;
    frame->bank = bank;
    return 0;
}

int dotr_practice_cards_capture_join(dotr_practice_card_frame_t *frame, dotr_field_packet_buffer_t *join) {
    if(!frame || !frame->bank || !join || !join->packets || join->bytes ||
       join->capacity < DOTR_PRACTICE_JOIN_BYTES || ((uintptr_t)join->packets & 31u))
        return -EINVAL;
    if(frame->join_output || frame->pending_count)
        return -EBUSY;
    const int count = dotr_duel_capture_join_cards(frame->join);
    if(count<0) return count;
    int n=dotr_duel_capture_popup_cards(frame->popup);
    if(n<0) return n;
    if(n) {
        dotr_duel_hand_media_t *m=frame->bank->media;
        int rc=select_rows(m->pictures->cache,m->field.open,frame->popup,n,frame->popup_rows);
        if(rc) return rc;
        frame->popup_count=n;
        if(frame->phase==CARD_DONE && !count) frame->phase=CARD_POPUP;
    }
    if(count <= 0)
        return count;
    dotr_duel_hand_media_t *media = frame->bank->media;
    const int status = select_rows(media->pictures->cache, media->field.open,
                                 frame->join, count, frame->join_rows);
    if(status < 0)
        return status;
    frame->join_count = count;
    frame->join_output = join;
    if(frame->phase == CARD_DONE)
        frame->phase = CARD_JOIN;
    return count;
}

static int prepare_to(dotr_practice_card_frame_t *frame, const dotr_duel_card_draw_t *cards,
                       const uint16_t *rows, unsigned count, const dotr_duel_card_skin_view_t backs[2],
                       void *packets, size_t capacity, size_t *used) {
    dotr_practice_card_bank_t *bank = frame->bank;
    if(!count)
        return 0;
    if(bank->count >= DOTR_PRACTICE_CARD_BATCHES)
        return -ENOSPC;
    if(count > DOTR_HAND_CARD_COUNT)
        return -EOVERFLOW;
    if(!frame->pending_count) {
        dotr_duel_hand_draw_t batch = {.count = count};
        uint16_t padded_rows[DOTR_HAND_CARD_COUNT] = {0};
        memcpy(batch.cards, cards, count * sizeof(*cards));
        memcpy(padded_rows, rows, count * sizeof(*rows));
        const int status = dotr_duel_hand_media_begin(bank->media, &batch, padded_rows,
                                   frame->back_generation, packets, capacity, *used);
        if(status < 0)
            return status;
        frame->pending_count = count;
    }
    const int status = dotr_duel_hand_media_poll(bank->media, frame->medium, backs,
                                               &bank->batches[bank->count], used);
    if(!status) {
        ++bank->count;
        frame->pending_count = 0;
    }
    return status;
}

static int prepare_batch(dotr_practice_card_frame_t *frame, const dotr_duel_card_draw_t *cards,
                          const uint16_t *rows, unsigned count,
                          const dotr_duel_card_skin_view_t backs[2]) {
    return prepare_to(frame, cards, rows, count, backs, frame->packets, frame->capacity, &frame->used);
}

static int prepare_anchor(dotr_practice_card_frame_t *frame, const dotr_duel_card_skin_view_t backs[2]) {
    const size_t tail = frame->anchor_start;
    /* Two independent four-pose trails in C543 and C600. Keep the six-card
     * media ABI, advancing only after a complete batch has been leased. */
    while(frame->next_anchor < frame->anchors.count) {
        unsigned i = frame->next_anchor, count = frame->anchors.count - i;
        if(count > DOTR_HAND_CARD_COUNT) count = DOTR_HAND_CARD_COUNT;
        int status = prepare_batch(frame, frame->anchors.cards + i, frame->anchor_rows + i,
                                   count, backs);
        if(status < 0) return status;
        frame->next_anchor += count;
    }
    if(frame->anchors.fragments) {
        /* C603 is a single fragmented draw. C610 can precede the strips
         * with the other intact card, which must follow them on replay. */
        if(!frame->anchors.count || frame->anchors.count > 2 ||
           (frame->anchors.count == 1 && frame->used != tail) || frame->anchors.offset > tail ||
           tail - frame->anchors.offset < sizeof(pvr_poly_hdr_t))
            return -EINVAL;
        const unsigned last = frame->anchors.count - 1;
        const dotr_duel_card_draw_t *draw = &frame->anchors.cards[last];
        if(draw->count) return -EINVAL;
        const dotr_duel_hand_frame_t *loan = &frame->bank->batches[frame->bank->count - 1];
        dotr_duel_card_binding_t binding;
        const int bound = dotr_duel_card_bind_effect(&binding, loan->cards[last].surface,
                                                     draw->material.large, draw->mode);
        if(bound < 0)
            return bound;
        memcpy((uint8_t *)frame->packets + frame->anchors.offset, &binding.header, sizeof(binding.header));
        frame->anchors.count = 0;
        frame->anchors.fragments = false;
        frame->phase = CARD_REQUESTS;
        return 0;
    }
    /* The overlay finishes its zero-key anchor after the other draws,
     * causing the original OT to replay it first. Move only its small
     * completed packet prefix ahead of its already captured tail. */
    const size_t anchor_bytes = frame->used - tail;
    const size_t offset = frame->anchors.offset;
    enum { CARD_BYTES = sizeof(pvr_poly_hdr_t) + DOTR_CARD_CORNERS * sizeof(pvr_vertex_t) };
    if(offset > tail || anchor_bytes > DOTR_EFFECT_CARD_COUNT * CARD_BYTES)
        return -EOVERFLOW;
    /* An all-card anchor at the tail is already in place. Move mixed anchors
     * in bounded chunks without putting five cards' packets on the SH-4 stack. */
    if(offset != tail) {
        _Alignas(32) uint8_t scratch[DOTR_CLASH_CARD_COUNT * CARD_BYTES];
        uint8_t *packets = frame->packets;
        for(size_t done = 0; done < anchor_bytes;) {
            const size_t left = anchor_bytes - done;
            const size_t n = left < sizeof(scratch) ? left : sizeof(scratch);
            dotr_packet_move(scratch, packets + tail + done, n);
            dotr_packet_move(packets + offset + done + n, packets + offset + done, tail - offset);
            dotr_packet_move(packets + offset + done, scratch, n);
            done += n;
        }
    }
    frame->anchors.count = 0;
    frame->phase = CARD_REQUESTS;
    return 0;
}

int dotr_practice_cards_prepare(dotr_practice_card_frame_t *frame, uint32_t medium,
                                const dotr_duel_card_skin_view_t backs[2], size_t *written) {
    if(!frame || !frame->bank || !written)
        return -EINVAL;
    if(frame->failure)
        return frame->failure;
    if(medium != frame->medium)
        return frame->failure = -ESTALE;

    int status = frame->phase == CARD_ANCHORS ? prepare_anchor(frame, backs) : 0;
    while(!status && frame->phase == CARD_REQUESTS && frame->next_request < frame->requests_count) {
        const unsigned left = frame->requests_count - frame->next_request;
        const unsigned count = left < DOTR_HAND_CARD_COUNT ? left : DOTR_HAND_CARD_COUNT;
        status = prepare_batch(frame, frame->requests + frame->next_request,
                               frame->request_rows + frame->next_request, count, backs);
        if(status < 0)
            break;
        frame->next_request += count;
    }
    if(!status && frame->phase == CARD_REQUESTS)
        frame->phase = CARD_BASES;
    if(!status && frame->phase == CARD_BASES) {
        if(frame->leaders.count)
            status = dotr_duel_leader_append(frame->bases, &frame->leaders, &frame->view,
                                               frame->packets, frame->capacity, &frame->used);
        if(!status)
            frame->phase = CARD_SELECTED;
    }
    if(!status && frame->phase == CARD_SELECTED) {
        if(frame->leaders.selected.count)
            status = prepare_batch(frame, &frame->leaders.selected, &frame->selected_row, 1, backs);
        if(!status)
            frame->phase = CARD_HAND;
    }
    if(!status && frame->phase == CARD_HAND) {
        status = prepare_batch(frame, frame->hand.cards, frame->hand_rows, frame->hand.count, backs);
        if(!status)
            frame->phase = frame->join_count ? CARD_JOIN : CARD_POPUP;
    }
    if(!status && frame->phase == CARD_JOIN) {
        dotr_field_packet_buffer_t *join = frame->join_output;
        status = prepare_to(frame, frame->join, frame->join_rows, frame->join_count, backs,
                            join->packets, join->capacity, &join->bytes);
        if(!status)
            frame->phase = CARD_POPUP;
    }
    if(!status && frame->phase == CARD_POPUP) {
        status=prepare_to(frame,frame->popup,frame->popup_rows,frame->popup_count,backs,
                          frame->popup_packets,sizeof(frame->popup_packets),&frame->popup_bytes);
        if(!status)
            frame->phase = CARD_DONE;
    }
    if(status < 0)
        return status == -EAGAIN ? status : (frame->failure = status);
    *written = frame->used;
    frame->bank = NULL;
    frame->join_output = NULL;
    frame->join_count = 0;
    return 0;
}

int dotr_practice_card_bank_retire(dotr_practice_card_bank_t *bank) {
    if(!bank)
        return -EINVAL;
    while(bank->count) {
        const int status = dotr_duel_hand_media_release(bank->media, &bank->batches[bank->count - 1]);
        if(status < 0)
            return status;
        --bank->count;
    }
    bank->media = NULL;
    return 0;
}

int dotr_practice_cards_discard(dotr_practice_card_frame_t *frame) {
    if(!frame)
        return -EINVAL;
    if(!frame->bank)
        return 0;
    if(frame->pending_count) {
        const int status = dotr_duel_hand_media_discard(frame->bank->media);
        if(status < 0)
            return status;
        frame->pending_count = 0;
    }
    const int status = dotr_practice_card_bank_retire(frame->bank);
    if(!status)
        frame->bank = NULL;
    return status;
}
