#ifndef DOTR_DUEL_FIELD_CARD_MEDIA_H
#define DOTR_DUEL_FIELD_CARD_MEDIA_H

#include "duel_card_cache.h"
#include "duel_large_card_io.h"
#include "vram_read.h"

/* Fill an exclusive field surface, including its clamp padding. Retry
 * with the same read, destination and role until the transfer retires. */
int dotr_duel_field_base_step(dotr_vram_read_t *, pvr_txr_surface_t *, unsigned role);

/* Optional single-medium duel cache. Only the original indexed skins and
 * untinted bases survive composition. Names, art, stats and loans stay live. */
struct dotr_duel_frames {
    unsigned hand_valid, field_valid, clash_valid;
    uint8_t hand[8][DOTR_CARD_SKIN_BYTES];
    uint16_t field[10][DOTR_FIELD_CARD_WORDS];
    uint8_t clash[8][DOTR_CLASH_FRAME];
};

typedef struct {
    pvr_txr_residency_t cache;
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    pvr_txr_residency_handle_t reservation;
    pvr_txr_surface_t *reserved;
    dotr_duel_small_card_key_t *keys;
    struct dotr_duel_frames *frames;
    uint8_t *scratch;
    size_t scratch_bytes;
    dotr_duel_small_card_key_t pending;
    uint64_t session;
    uint32_t next_id, transfer;
    bool open, loading, base_ready, face_ready, unknown, clash;
} dotr_duel_field_card_media_t;

/* The scene budgets the number of unique ready or render-pinned faces.
 * A full slot is 16 KiB. Use one stable owner across capture and retirement. */
int dotr_duel_field_card_media_open(dotr_duel_field_card_media_t *owner, unsigned capacity);
/* The serialized hand owner may expand this workspace between field
 * compositions, even in a hand-only scene. Close after all readers drain. */
int dotr_duel_field_card_hand_canvas(dotr_duel_field_card_media_t *owner);
int dotr_duel_field_card_find(dotr_duel_field_card_media_t *owner, const dotr_duel_small_card_key_t *key,
                              dotr_duel_small_card_loan_t *loan);

/* Prepare only a miss. Call again with the same key and captured material
 * after servicing SzFile. Untinted non-faces DMA into an unpublished slot.
 * Keep it reserved through verification, or drain before discarding it. */
int dotr_duel_field_card_prepare(dotr_duel_field_card_media_t *owner, const dotr_duel_small_card_key_t *key,
                                 const dotr_duel_card_material_t *material, bool campaign_backs,
                                 dotr_model_verify_t verify);
/* Pass art only for a picture override. Standard faces use the read window. */
int dotr_duel_field_card_publish(dotr_duel_field_card_media_t *owner, const dotr_duel_card_material_t *material,
                                 const dotr_duel_card_art_view_t *art, dotr_duel_small_card_loan_t *loan);

/* The loan belongs to the recorded bank until its last render COMPLETE. */
int dotr_duel_field_card_release(dotr_duel_field_card_media_t *owner, dotr_duel_small_card_loan_t *loan);
int dotr_duel_field_card_discard(dotr_duel_field_card_media_t *owner);
int dotr_duel_field_card_close(dotr_duel_field_card_media_t *owner);

#endif
