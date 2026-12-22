#ifndef DOTR_CAMPAIGN_MAP_EFFECTS_H
#define DOTR_CAMPAIGN_MAP_EFFECTS_H
#include "retained_field.h"

/* Shared by the two map sets, until all sampled frames have retired. */
int dotr_map_fx_poll(void);
int dotr_map_fx_capture(dotr_field_packet_buffer_t *out, float x, float y);
int dotr_map_fx_activate(void);
int dotr_map_fx_close(void);
#endif
