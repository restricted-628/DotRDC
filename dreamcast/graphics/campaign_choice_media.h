#ifndef DOTR_CAMPAIGN_CHOICE_MEDIA_H
#define DOTR_CAMPAIGN_CHOICE_MEDIA_H

#include "campaign_window_draw.h"

enum { DOTR_CHOICE_SCRATCH_BYTES = 8192 };

typedef struct {
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    pvr_ptr_t backing[DOTR_CHOICE_LABELS];
    pvr_txr_surface_t surfaces[DOTR_CHOICE_LABELS], start;
    uint32_t start_palette[16];
    dotr_campaign_choice_materials_t materials;
    uint16_t messages[DOTR_CHOICE_LABELS];
    uint32_t medium, request, last_lease, leases[3];
    void *scratch;
    unsigned next, event, bank, start_bank;
    int failure;
    bool ready, held, cancelling, closing, start_active;
} dotr_campaign_choice_media_t;

/* The owner shares the active authored dialogue PAL4 palette. The caller
 * keeps that bank assigned through the last choice render retirement and
 * keeps the independent Start PAL4 bank and the aligned scratch through verified transfer retirement. */
int dotr_campaign_choice_media_begin(dotr_campaign_choice_media_t *owner, unsigned event,
                                      uint32_t medium, unsigned bank, unsigned start_bank, void *scratch, size_t capacity);
int dotr_campaign_choice_media_poll(dotr_campaign_choice_media_t *owner, uint32_t medium,
                                     dotr_model_verify_t verify);
int dotr_campaign_choice_media_acquire(dotr_campaign_choice_media_t *owner, uint32_t medium,
                                        const dotr_campaign_choice_materials_t **materials, uint32_t *lease);
int dotr_campaign_choice_media_activate(dotr_campaign_choice_media_t *owner, uint32_t lease);
int dotr_campaign_choice_media_release(dotr_campaign_choice_media_t *owner, uint32_t lease);
int dotr_campaign_choice_media_close(dotr_campaign_choice_media_t *owner);

#endif
