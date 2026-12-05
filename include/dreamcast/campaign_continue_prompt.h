#ifndef DOTR_CAMPAIGN_CONTINUE_PROMPT_H
#define DOTR_CAMPAIGN_CONTINUE_PROMPT_H

#include "dreamcast/duel_window_icon.h"

/* Call once at the source BUTTON_WAIT site after text and speaker chrome.
 * On success a zero width skips drawing. Retain the capture through retries
 * and append with the already leased window icon materials. */
int dotr_campaign_continue_capture(dotr_duel_window_icon_t *out);

#endif
