#ifndef DOTR_CAMPAIGN_NAME_CHROME_H
#define DOTR_CAMPAIGN_NAME_CHROME_H

#include "dreamcast/campaign_name.h"
#include "dreamcast/campaign_window.h"

typedef enum {
    DOTR_NAME_CHROME_TITLE,
    DOTR_NAME_CHROME_ENTRY,
    DOTR_NAME_CHROME_LEGEND,
    DOTR_NAME_CHROME_SELECTION,
} dotr_name_chrome_t;

/* The phase order is the real Taku_Camp_Event_Name order. This function
 * consumes a capture and never ticks the game during packet replay. */
int dotr_campaign_name_emit_chrome(const dotr_campaign_ui_sink_t *sink,
                                   const dotr_campaign_name_frame_t *frame,
                                   dotr_name_chrome_t phase);

#endif
