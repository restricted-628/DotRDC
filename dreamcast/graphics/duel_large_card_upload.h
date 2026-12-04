#ifndef DOTR_DUEL_LARGE_CARD_UPLOAD_H
#define DOTR_DUEL_LARGE_CARD_UPLOAD_H

#include <dc/pvr/pvr_txr.h>

#include "duel_large_card_canvas.h"

typedef struct {
    pvr_txr_residency_t *cache;
    pvr_txr_residency_handle_t handle;
    pvr_txr_surface_t *surface;
    dotr_duel_card_material_t material;
    unsigned next_band;
} dotr_duel_large_card_upload_t;

/* Reserve an unpublished ARGB1555 surface in the caller's budgeted cache.
 * The upload and the cache stay at stable addresses on the scene thread. */
int dotr_duel_large_card_upload_begin(dotr_duel_large_card_upload_t *upload, pvr_txr_residency_t *cache,
                                       uint32_t identifier, const dotr_duel_card_material_t *material);

/* Write one ordered band with the checked blocking surface upload. Keep the
 * material's palette, picture and detail identities fixed across bands.
 * The caller retains each verified file view through this call. */
int dotr_duel_large_card_upload_band(dotr_duel_large_card_upload_t *upload, unsigned band,
                                      uint16_t *tiles, size_t words, const uint8_t *indices,
                                      size_t bytes, const uint16_t palette[256],
                                      const dotr_duel_card_art_view_t *art,
                                      const dotr_duel_large_card_detail_t *detail);

/* The caller inherits the reservation's sample pin on success. Unpin
 * after the last bank replay and matching render COMPLETE. */
int dotr_duel_large_card_upload_publish(dotr_duel_large_card_upload_t *upload,
                                         pvr_txr_residency_handle_t *handle, const pvr_txr_surface_t **surface);

/* Abandon an unpublished slot after retiring the owner's file request. */
int dotr_duel_large_card_upload_abort(dotr_duel_large_card_upload_t *upload);

#endif
