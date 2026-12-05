#ifndef DOTR_CAMPAIGN_NAME_TILES_H
#define DOTR_CAMPAIGN_NAME_TILES_H

#include <dc/pvr.h>
#include <dc/pvr/pvr_txr.h>
#include "dreamcast/campaign_name.h"
#include "retained_field.h"

enum { DOTR_NAME_TILE_SIDE = 128 };

/* Keep the separate tinted tile atlas and its PAL8 bank live through
 * matching render COMPLETE, independently of the PAL4 name glyphs. */
int dotr_name_tiles_bind(pvr_poly_hdr_t *header, const pvr_txr_surface_t *surface, unsigned bank);
int dotr_name_tiles_append(const pvr_poly_hdr_t *header, const dotr_campaign_name_frame_t *frame,
                           dotr_field_packet_buffer_t *ordered);

#endif
