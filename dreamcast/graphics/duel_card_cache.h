#ifndef DOTR_DUEL_CARD_CACHE_H
#define DOTR_DUEL_CARD_CACHE_H

#include "duel_card_canvas.h"
#include "duel_card_draw_pvr.h"

enum { DOTR_CARD_BANK_MAX = 3 * DOTR_HAND_CARD_COUNT };

typedef struct {
    uint32_t sources;
    uint16_t row, attack, defense, name;
    uint8_t face, skin, level, stats, tint_mode, tint[4], attribute;
} dotr_duel_small_card_key_t;

/* Canonical cache identity. Large-source faces also use their authored
 * name and attribute. Pose, camera and hidden card identity are excluded. */
dotr_duel_small_card_key_t dotr_duel_card_make_key(const dotr_duel_card_material_t *material,
                                                 uint32_t sources, uint16_t row);
bool dotr_duel_card_same_key(const dotr_duel_small_card_key_t *a, const dotr_duel_small_card_key_t *b);

typedef struct {
    pvr_txr_residency_t cache;
    pvr_txr_residency_slot_t slots[DOTR_CARD_BANK_MAX];
    pvr_txr_surface_t surfaces[DOTR_CARD_BANK_MAX];
    dotr_duel_small_card_key_t keys[DOTR_CARD_BANK_MAX];
    uint64_t session;
    uint32_t next_id;
    bool open, unknown;
} dotr_duel_small_card_cache_t;

typedef struct {
    const pvr_txr_surface_t *surface;
    pvr_txr_residency_handle_t handle;
    uint64_t session;
} dotr_duel_small_card_loan_t;

/* The scene admits its budget before opening. One 64 KiB twiddled surface
 * per slot. Keep the owner at the same address until it closes. */
int dotr_duel_small_card_cache_open(dotr_duel_small_card_cache_t *owner, unsigned capacity);

/* Try a retained hit first. A cold call requires the verified source
 * views and a 32-byte-aligned 64 KiB CPU canvas. source_generation names
 * the selected package/media and, for the category-9 back, its variant.
 * Keep the returned loan through all frame replay and matching COMPLETE. */
int dotr_duel_small_card_cache_acquire(dotr_duel_small_card_cache_t *owner,
                                      const dotr_duel_card_material_t *material,
                                      uint32_t source_generation, uint16_t picture_row,
                                      const dotr_duel_card_skin_view_t *skin,
                                      const dotr_duel_card_art_view_t *art,
                                      uint16_t *scratch, dotr_duel_small_card_loan_t *out);
int dotr_duel_small_card_cache_release(dotr_duel_small_card_cache_t *owner,
                                      dotr_duel_small_card_loan_t *loan);
int dotr_duel_small_card_cache_close(dotr_duel_small_card_cache_t *owner);

typedef struct {
    uint32_t generation;
    uint16_t row;
    const dotr_duel_card_skin_view_t *skin;
    const dotr_duel_card_art_view_t *art;
} dotr_duel_hand_source_t;

typedef struct {
    dotr_duel_small_card_loan_t cards[DOTR_HAND_CARD_COUNT];
    uint8_t count;
} dotr_duel_hand_frame_t;

/* Resolve the captured actors in source order. Palette/art bytes only
 * need to live through preparation. The resulting texture loans belong
 * to the recorded bank until its last render. Call again after media
 * readiness using the same capture, without repeating actor updates. */
int dotr_duel_small_hand_append(dotr_duel_small_card_cache_t *cache,
                                const dotr_duel_hand_draw_t *draw,
                                const dotr_duel_hand_source_t *sources,
                                uint16_t *scratch, void *packets, size_t capacity,
                                size_t *written, dotr_duel_hand_frame_t *frame);
int dotr_duel_small_hand_release(dotr_duel_small_card_cache_t *cache,
                                 dotr_duel_hand_frame_t *frame);

#endif
