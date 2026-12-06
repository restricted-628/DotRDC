#ifndef DOTR_CAMPAIGN_NAME_FONT_H
#define DOTR_CAMPAIGN_NAME_FONT_H

#include <dc/pvr.h>
#include <dc/pvr/pvr_txr.h>
#include "dreamcast/campaign_name.h"
#include "model_range.h"
#include "retained_field.h"

/* Member 0 is the padded palette. Other members form one contiguous texture.
 * The scene releases each reader borrow after the staging copy retires. */
unsigned dotr_name_font_members(void);
size_t dotr_name_font_file_bytes(void);
const dotr_model_extent_t *dotr_name_font_extent(unsigned member);
int dotr_name_font_begin(dotr_model_reader_t *reader, unsigned member, void *scratch,
                         size_t capacity, dotr_model_verify_t verify, uint32_t *generation);
void dotr_name_font_dimensions(unsigned *width, unsigned *height);
int dotr_name_font_bind(pvr_poly_hdr_t *header, const pvr_txr_surface_t *surface, unsigned pal4_bank);

/* Append text at the two authored points around the selection border.
 * The scene keeps the atlas and palette resident through render COMPLETE. */
int dotr_name_font_append_legend(const pvr_poly_hdr_t *header, const dotr_campaign_name_frame_t *frame,
                                dotr_field_packet_buffer_t *ordered);
int dotr_name_font_append_grid(const pvr_poly_hdr_t *header, const dotr_campaign_name_frame_t *frame,
                               dotr_field_packet_buffer_t *ordered);
int dotr_name_font_append_entered(const pvr_poly_hdr_t *header, const dotr_campaign_name_frame_t *frame,
                                  dotr_field_packet_buffer_t *ordered);

#endif
