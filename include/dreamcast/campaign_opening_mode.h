#ifndef DOTR_CAMPAIGN_OPENING_MODE_H
#define DOTR_CAMPAIGN_OPENING_MODE_H

#include <stdint.h>

struct dotr_campaign_stone_mode;

/* Explicit selection by the complete retained mode-11 renderer. Install
 * before the opening is requested. Passing NULL detaches a retired owner. */
int dotr_campaign_opening_mode_install(const struct dotr_campaign_stone_mode *mode);

int dotr_campaign_opening_mode_selected(void);
void dotr_campaign_opening_request_narration(void);

/* The init call returns 1 for a native claim and 0 for the ordinary reader.
 * Negative values are terminal. The phase-3 poll returns -EAGAIN pending. */
int dotr_campaign_opening_mode_begin(void);
int dotr_campaign_opening_mode_poll(void);

/* Clear the same incoming texture and model slots as merge 14. The
 * retained opening supplies its own cooked effect surfaces. */
void dotr_text_prepare_native_opening(void);

#endif
