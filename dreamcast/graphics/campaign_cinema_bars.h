#ifndef DOTR_CAMPAIGN_CINEMA_BARS_H
#define DOTR_CAMPAIGN_CINEMA_BARS_H

#include "retained_field.h"
#include "dreamcast/campaign_cinema.h"

enum { DOTR_CAMPAIGN_CINEMA_BYTES = 9 * 32 };

/* One mode-after capture in authored UI order. Replays hold the emitted
 * packets and do not enter the game cinema state machine again. */
int dotr_campaign_cinema_append(dotr_field_packet_buffer_t *ordered);

int dotr_campaign_cinema_append_captured(const dotr_campaign_cinema_bar_t bars[2],
                                         dotr_field_packet_buffer_t *ordered);
#endif
