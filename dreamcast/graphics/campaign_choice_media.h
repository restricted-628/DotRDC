#ifndef DOTR_CAMPAIGN_CHOICE_MEDIA_H
#define DOTR_CAMPAIGN_CHOICE_MEDIA_H

#include "campaign_window_draw.h"

typedef struct {
    dotr_vram_read_t direct;
    pvr_ptr_t backing[DOTR_CHOICE_LABELS];
    pvr_txr_surface_t surfaces[DOTR_CHOICE_LABELS];
    pvr_ptr_t labels;
    dotr_campaign_speaker_label_t speakers[2];
    dotr_campaign_choice_materials_t materials;
    uint16_t messages[DOTR_CHOICE_LABELS];
    uint32_t medium, last_lease, leases[3];
    dotr_campaign_font_t font;
    unsigned next, event, start_bank;
    int failure;
    bool ready, closing, start_active;
} dotr_campaign_choice_media_t;

/* Speaker and choice frames share the same lease. Keep the dialogue and
 * independent Start PAL4 banks assigned through the last sampling ticket. */
int dotr_campaign_choice_media_begin(dotr_campaign_choice_media_t *owner, unsigned event,
                                      uint32_t medium, unsigned bank, unsigned start_bank);
int dotr_campaign_choice_media_poll(dotr_campaign_choice_media_t *owner, uint32_t medium);
int dotr_campaign_choice_media_acquire(dotr_campaign_choice_media_t *owner, uint32_t medium,
                                        const dotr_campaign_choice_materials_t **materials, uint32_t *lease);
int dotr_campaign_choice_media_activate(dotr_campaign_choice_media_t *owner, uint32_t lease, bool use_start);
int dotr_campaign_choice_media_release(dotr_campaign_choice_media_t *owner, uint32_t lease);
int dotr_campaign_choice_media_close(dotr_campaign_choice_media_t *owner);

#endif
