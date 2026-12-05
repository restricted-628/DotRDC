#ifndef DOTR_GRAPHICS_CAMPAIGN_NARRATION_H
#define DOTR_GRAPHICS_CAMPAIGN_NARRATION_H

#include "dreamcast/campaign_narration.h"
#include "model_range.h"
#include "retained_field.h"

#include <dc/pvr/pvr_txr.h>

enum { DOTR_NARRATION_SURFACES = 6 };

typedef struct {
    dotr_model_reader_t reader;
    pvr_txr_surface_t surfaces[DOTR_NARRATION_SURFACES];
    pvr_poly_hdr_t headers[DOTR_NARRATION_SURFACES];
    uint32_t medium, generation;
    unsigned next_read;
    bool acquired, cancel_requested;
    int failure;
} dotr_campaign_narration_t;

/* Serial verified staging, with the opening owner's shared scratch. */
int dotr_campaign_narration_poll(dotr_campaign_narration_t *owner, uint32_t medium,
                                 void *scratch, dotr_model_verify_t verify);
int dotr_campaign_narration_append(const dotr_campaign_narration_t *owner, uint32_t medium,
                                   const dotr_campaign_narration_frame_t *frame,
                                   dotr_field_packet_buffer_t *ui);
/* Caller holds all source surfaces until every referencing bank retires. */
int dotr_campaign_narration_close(dotr_campaign_narration_t *owner);

#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
#include "dreamcast/campaign_opening_after.h"
int dotr_campaign_departure_panels_poll(dotr_campaign_narration_t *owner, uint32_t medium,
                                        void *scratch, dotr_model_verify_t verify);
int dotr_campaign_departure_panels_append(const dotr_campaign_narration_t *owner, uint32_t medium,
                                          const dotr_campaign_opening_after_t *after,
                                          dotr_field_packet_buffer_t *ui);
#endif

#endif
