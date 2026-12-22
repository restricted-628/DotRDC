#ifndef DOTR_CAMPAIGN_CINEMA_H
#define DOTR_CAMPAIGN_CINEMA_H

#include <stdint.h>

typedef struct {
    int16_t xy[8];
    int16_t depth;
} dotr_campaign_cinema_bar_t;

/* Advance the original zero-fade cinema state once and capture its bars.
 * Invoke in place of Taku_Camp_CINEMA_CUT at its mode-after draw site. */
void dotr_campaign_cinema_capture(dotr_campaign_cinema_bar_t bars[2]);

#endif
