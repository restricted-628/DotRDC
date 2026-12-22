#ifndef DOTR_CAMPAIGN_CHOICE_H
#define DOTR_CAMPAIGN_CHOICE_H

#include <stdbool.h>
#include "dreamcast/campaign_window.h"

enum { DOTR_CHOICE_CONFIRM = 0, DOTR_CHOICE_TOP = 1, DOTR_CHOICE_BOTTOM = 2, DOTR_CHOICE_LABELS = 3 };

typedef struct {
    uint16_t event;
    uint8_t progress, selected;
    bool visible, ready;
} dotr_campaign_choice_frame_t;

typedef struct {
    dotr_campaign_ui_sink_t ui;
    int (*start)(void *user, int x, int y);
    int (*label)(void *user, unsigned label, int x, int y, unsigned brightness);
} dotr_campaign_choice_sink_t;

/* Capture the pre-tick visual state at the real event-window draw, then
 * advance the authored clock once. Decision and input stay game-owned. */
int dotr_campaign_choice_capture(dotr_campaign_choice_frame_t *frame);
int dotr_campaign_choice_emit(const dotr_campaign_choice_sink_t *sink,
                              const dotr_campaign_choice_frame_t *frame);
int dotr_campaign_choice_label_ids(unsigned event, uint16_t ids[DOTR_CHOICE_LABELS]);

#endif
