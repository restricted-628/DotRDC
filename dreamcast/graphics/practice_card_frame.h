#ifndef DOTR_GRAPHICS_PRACTICE_CARD_FRAME_H
#define DOTR_GRAPHICS_PRACTICE_CARD_FRAME_H

#include "duel_hand_media.h"
#include "duel_leader_base_draw.h"
#include "retained_field.h"

enum {
    DOTR_FIELD_REQUEST_CAPACITY = DOTR_RULE_CARD_COUNT + DOTR_CARD_REQUEST_COUNT,
    /* The authored request table is bounded independently of the hand.
     * Selected card and hand follow the leader bases in separate batches. */
    DOTR_PRACTICE_CARD_BATCHES =
        (DOTR_FIELD_REQUEST_CAPACITY + DOTR_HAND_CARD_COUNT - 1) / DOTR_HAND_CARD_COUNT + 6,
    DOTR_PRACTICE_JOIN_BYTES = 2 * (sizeof(pvr_poly_hdr_t) + 4 * sizeof(pvr_vertex_t)),
};

typedef struct {
    dotr_duel_hand_media_t *media;
    dotr_duel_hand_frame_t batches[DOTR_PRACTICE_CARD_BATCHES];
    unsigned count;
} dotr_practice_card_bank_t;

/* Only the next private bank holds game captures. Previously published
 * banks keep their packets and texture loans without retaining captures. */
typedef struct {
    dotr_practice_card_bank_t *bank;
    const dotr_duel_leader_material_t *bases;
    dotr_model_view_t view;
    dotr_duel_card_draw_t requests[DOTR_FIELD_REQUEST_CAPACITY];
    dotr_duel_leader_layer_t leaders;
    dotr_duel_hand_draw_t hand;
    dotr_duel_effect_cards_t anchors;
    dotr_duel_card_draw_t join[2];
    dotr_field_packet_buffer_t *join_output;
    dotr_field_packet_buffer_t *cutout;
    unsigned join_count;
    dotr_duel_card_draw_t popup[5];
    unsigned popup_count;
    size_t popup_bytes;
    _Alignas(32) uint8_t popup_packets[5*(sizeof(pvr_poly_hdr_t)+4*sizeof(pvr_vertex_t))];
    unsigned next_anchor;
    size_t anchor_start;
    void *packets;
    size_t capacity, used;
    uint32_t medium, back_generation;
    unsigned requests_count, next_request, phase, pending_count;
    int failure;
    /* A second simultaneous damage/defeat draw has its own field offset.
     * This belongs to the pending capture only, never to a replay bank. */
    dotr_duel_effect_cards_t second_clash;
} dotr_practice_card_frame_t;

/* Run once at the original DrawAllCard slot after applying the game view.
 * The caller holds the HUD window lease supplying bases and an exclusive
 * hand-media queue through prepare or discard. A budgeted field cache
 * admits large-source board and selected cards at field resolution.
 * The hand keeps its small-card canvas. */
int dotr_practice_cards_capture(dotr_practice_card_frame_t *frame, dotr_practice_card_bank_t *bank,
                                dotr_duel_hand_media_t *media, const dotr_duel_leader_material_t *bases,
                                const dotr_model_view_t *view, uint32_t medium, uint32_t back_generation,
                                void *packets, size_t capacity, size_t used);

/* Snapshot fusion/equip cards before any media retry. Their packet storage
 * borrows the tail of the same frame's ordered UI range. */
int dotr_practice_cards_capture_join(dotr_practice_card_frame_t *frame,
                                     dotr_field_packet_buffer_t *join);

/* Continue after a file pump without running the game capture again. The
 * ordered span's extent becomes visible only after every layer succeeds. */
int dotr_practice_cards_prepare(dotr_practice_card_frame_t *frame, uint32_t medium,
                                const dotr_duel_card_skin_view_t backs[2], size_t *written);

/* Finish any transfer cancellation before releasing a private bank.
 * Preserve frame and bank custody while a retry or refusal is outstanding. */
int dotr_practice_cards_discard(dotr_practice_card_frame_t *frame);

/* Release a published bank after its last replay and render COMPLETE. */
int dotr_practice_card_bank_retire(dotr_practice_card_bank_t *bank);

#endif
