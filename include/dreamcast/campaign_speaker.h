#ifndef DOTR_CAMPAIGN_SPEAKER_H
#define DOTR_CAMPAIGN_SPEAKER_H

#include <stdbool.h>
#include <stdint.h>
#include "dreamcast/campaign_window.h"

typedef struct {
    uint16_t message;        /* Existing campaign message table. */
    int16_t slide_x, slide_y;
    uint8_t side_style;
    bool visible;
} dotr_campaign_speaker_window_t;

/* Capture the authored speaker chrome and update its face request at the
 * Taku_Camp_TEXT_WHO site. The separate ShFace part capture runs later,
 * after the rest of the campaign chrome, as in SzGame_ModeDrawAfter. */
int dotr_campaign_speaker_capture(dotr_campaign_speaker_window_t out[2]);

typedef struct {
    dotr_campaign_ui_sink_t ui;
    int (*name)(void *context, unsigned message, int x, int y);
} dotr_campaign_speaker_sink_t;

int dotr_campaign_speaker_emit(const dotr_campaign_speaker_sink_t *sink,
                              const dotr_campaign_speaker_window_t speakers[2]);

#endif
