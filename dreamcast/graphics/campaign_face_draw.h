#ifndef DOTR_CAMPAIGN_FACE_DRAW_H
#define DOTR_CAMPAIGN_FACE_DRAW_H

#include <dc/pvr.h>
#include <dc/pvr/pvr_txr.h>

#include "dreamcast/campaign_face.h"
#include "retained_field.h"

typedef struct {
    pvr_poly_hdr_t header;
    unsigned resource;
} dotr_campaign_face_binding_t;

/* The owning frame keeps the authenticated texture and address generation
 * live across every replay and through its last COMPLETE. */
int dotr_campaign_face_bind(dotr_campaign_face_binding_t *out, unsigned resource,
                            const pvr_txr_surface_t *surface);
int dotr_campaign_face_append_set(const dotr_campaign_face_part_t *, size_t count,
    const dotr_campaign_face_binding_t *, unsigned first, unsigned length,
    dotr_field_packet_buffer_t *);
int dotr_campaign_face_append(const dotr_campaign_face_part_t *parts, size_t count,
    const dotr_campaign_face_binding_t bindings[2], dotr_field_packet_buffer_t *ordered);

#endif
