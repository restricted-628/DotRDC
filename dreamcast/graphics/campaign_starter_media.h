#ifndef DOTR_CAMPAIGN_STARTER_MEDIA_H
#define DOTR_CAMPAIGN_STARTER_MEDIA_H

#include "campaign_starter_draw.h"
#include "campaign_window_draw.h"
#include "duel_field_card_media.h"

enum { DOTR_STARTER_LABELS = 2 + DOTR_STARTER_CARDS + 2 };

typedef struct {
    dotr_duel_field_card_media_t cards;
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    pvr_ptr_t label_backing[DOTR_STARTER_LABELS];
    dotr_duel_small_card_loan_t loans[DOTR_STARTER_CARDS];
    dotr_campaign_starter_binding_t bindings[DOTR_STARTER_CARDS];
    dotr_campaign_starter_offer_t offer;
    pvr_txr_surface_t label_surfaces[DOTR_STARTER_LABELS];
    dotr_campaign_starter_tile_t labels[DOTR_STARTER_LABELS];
    uint32_t medium, transfer;
    unsigned next, next_label;
    int failure;
} dotr_campaign_starter_media_t;

/* Prepare the complete live offer before running its draw-time clocks.
 * The staging span is exclusive until the call succeeds or close retires
 * its reader. A ready owner holds all three textures through scene close. */
int dotr_campaign_starter_media_prepare(dotr_campaign_starter_media_t *owner,
    const dotr_campaign_starter_offer_t *offer, uint32_t medium,
    void *staging, size_t capacity, unsigned palette, dotr_model_verify_t verify);
int dotr_campaign_allegiance_prepare(dotr_campaign_starter_media_t *owner,
    uint32_t medium, unsigned palette);

int dotr_campaign_starter_stats_materials(const dotr_campaign_starter_media_t *owner,
    const dotr_campaign_choice_materials_t *choice, const dotr_campaign_starter_stats_t *frame,
    dotr_campaign_starter_stats_materials_t *out);

/* Borrow the same Start/Confirm binding. The two side labels stay
 * resident with the full offer until the opening owner's final release. */
int dotr_campaign_allegiance_materials(const dotr_campaign_starter_media_t *owner,
    const dotr_campaign_choice_materials_t *common, dotr_campaign_choice_materials_t *out);

/* Call only after retiring every world frame that sampled the offer. */
int dotr_campaign_starter_media_close(dotr_campaign_starter_media_t *owner);

#endif
