#ifndef DOTR_CAMPAIGN_CLOUD_H
#define DOTR_CAMPAIGN_CLOUD_H

#include "dreamcast/campaign_draw.h"
#include "retained_field.h"

/* Append the captured cloud to the ordered field pass after the stone
 * and before the authored effect and later window layers. */
int dotr_campaign_cloud_append(const dotr_campaign_cloud_t *cloud,
                               dotr_field_packet_buffer_t *field);

#endif
