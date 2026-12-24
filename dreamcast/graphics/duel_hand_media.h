#ifndef DOTR_DUEL_HAND_MEDIA_H
#define DOTR_DUEL_HAND_MEDIA_H

#include "duel_field_card_media.h"
#include "field_packets.h"
#include "gallery_queue.h"
#include "model_range.h"

typedef struct {
    dotr_duel_small_card_cache_t cache;
    dotr_duel_field_card_media_t field;
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    pvr_txr_residency_handle_t reservation;
    pvr_txr_surface_t *reserved;
    unsigned band;
    dotr_gallery_queue_t *pictures;
    dotr_model_verify_t verify;
    const dotr_duel_card_draw_t *cards;
    unsigned count;
    dotr_duel_hand_frame_t pending;
    uint16_t dealt[5];
    uint8_t dealt_count, next_dealt;
    bool warming_picture;
    uint16_t palette[256], back_palette[256];
    void *packets;
    size_t capacity, written;
    uint32_t medium, transfer, picture_ticket, back_generation;
    int failure;
    bool palette_ready, back_palette_ready, campaign_backs, skin_ready, reading_picture, active, closing, warmed;
} dotr_duel_hand_media_t;

/* A stable scene-thread owner, with a borrowed native picture queue.
 * Separate storage owns that queue and any direct device references. Only
 * this capture may request into it until its pending row read retires.
 * The caller supplies the positive medium epoch and an admitted VRAM budget. */
int dotr_duel_hand_media_open(dotr_duel_hand_media_t *owner, unsigned surfaces,
                              uint32_t medium, dotr_gallery_queue_t *pictures,
                              dotr_model_verify_t verify);

/* Use the named set-16 package only while the authored campaign mode-11
 * texture identity is held through the practice transition. Enable after
 * open, before any card capture. Other incoming source sets use the
 * explicit borrowed-back path. */
int dotr_duel_hand_media_enable_campaign_backs(dotr_duel_hand_media_t *owner);

/* Admit the budgeted 16 KiB field cache before beginning a practice
 * capture. Existing hand-only callers keep using their small-card cache. */
int dotr_duel_hand_media_enable_field(dotr_duel_hand_media_t *owner, unsigned surfaces);

/* Borrow the otherwise idle hand snapshot through loading retries. */
int dotr_duel_hand_media_warm(dotr_duel_hand_media_t *owner,
                              dotr_duel_hand_draw_t *scratch,
                              int (*collect)(dotr_duel_hand_draw_t *));
void dotr_duel_hand_media_hint(dotr_duel_hand_media_t *owner, const uint16_t rows[5], unsigned count);

/* Borrow the immutable draws, including their resolved artwork, until
 * poll succeeds or discard completes. They live in the pending frame. The packet
 * range stays private and writable until poll publishes it or discard
 * completes. Existing packet bytes before used remain untouched. */
int dotr_duel_hand_media_begin(dotr_duel_hand_media_t *owner,
                               const dotr_duel_card_draw_t *cards, unsigned count,
                               uint32_t back_generation, void *packets, size_t capacity, size_t used);

/* The normal SzFile pump runs between retries. The optional back views
 * must be verified for this medium, match owner 0/1 and remain bound
 * to the same back_generation from begin. Advance that generation when
 * the category-9 selection changes within the same medium.
 * Published textures belong to the bank until matching render COMPLETE.
 * Any terminal poll result requires discard before the next begin. */
int dotr_duel_hand_media_poll(dotr_duel_hand_media_t *owner, uint32_t medium,
                              const dotr_duel_card_skin_view_t backs[2],
                              dotr_duel_hand_frame_t *out, size_t *written,
                              dotr_field_packet_buffer_t *cutout);
int dotr_duel_hand_media_release(dotr_duel_hand_media_t *owner,
                                 dotr_duel_hand_frame_t *bank);
int dotr_duel_hand_media_discard(dotr_duel_hand_media_t *owner);
int dotr_duel_hand_media_close(dotr_duel_hand_media_t *owner);

#endif
