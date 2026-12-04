#ifndef DOTR_DUEL_WINDOW_MEDIA_H
#define DOTR_DUEL_WINDOW_MEDIA_H

#include "duel_window_assets.h"
#include "duel_hud_io.h"

typedef struct {
    dotr_duel_window_assets_t assets;
    dotr_model_reader_t reader;
    void *staging;
    uint32_t transfer, generation, medium;
    unsigned chunk;
    int failure;
    bool closing, cancel_requested, reader_leased;
} dotr_duel_window_media_t;

/* Begin and tick on the SzFile owner thread outside SzFile_DoRequestS.
 * The caller passes one admitted medium token and a digest verifier.
 * The ready result publishes the complete texture pair atomically. */
int dotr_duel_window_media_begin(dotr_duel_window_media_t *owner, uint32_t medium, unsigned first_bank);
int dotr_duel_window_media_poll(dotr_duel_window_media_t *owner, uint32_t medium,
                                dotr_model_verify_t verify);
int dotr_duel_window_media_acquire(dotr_duel_window_media_t *owner, uint32_t medium,
                                   dotr_duel_window_view_t *view);
/* Existing frame loans still activate/release through owner->assets.
 * Removing this owner requires both file and render retirement. */
int dotr_duel_window_media_close(dotr_duel_window_media_t *owner);

#endif
