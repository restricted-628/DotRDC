#ifndef DOTR_PRACTICE_SELECTION_TINT_H
#define DOTR_PRACTICE_SELECTION_TINT_H

#include "practice_opaque_stage.h"

typedef struct {
    pvr_txr_surface_t target;
    pvr_render_ticket_t ticket;
    const void *coverage, *post;
    size_t post_bytes;
    void *color_packets;
    size_t bytes;
    unsigned x, y, width, height, phase;
    uint32_t additive_rgb;
    uint8_t fog[3];
    bool snapshot, matte;
    uint8_t fade_alpha; /* nonzero only for a partially visible map leader */
    uint8_t shift_x, shift_y; /* intermediate texture scale, independent of geometry */
    int failure;
} dotr_practice_tint_t;

int dotr_practice_tint_mask(dotr_practice_tint_t *mask, const dotr_practice_tint_t *image);

/* Untinted opaque model snapshot. Same crop, visibility and tracked RTT
 * lifetime as the selected actor, without the additive pass. */
int dotr_practice_tint_prepare_snapshot(dotr_practice_tint_t *tint,
    const dotr_field_packet_buffer_t *coverage, const uint8_t fog[4],
    void *color_packets, size_t capacity, bool compact);

/* Replay the selected opaque tile's projected strips as an additive,
 * depth-equal color layer. No RTT, scratch allocation or depth writes. */
int dotr_practice_tile_tint_append(const dotr_practice_selected_tile_t *tile,
                                   dotr_field_packet_buffer_t *field);

/* Selected actor's mode-1 additive tint with the opaque nominal base.
 * Texture coverage was verified by the private actor plan. Preserve
 * private-target routing when post-gain alpha rounds to zero. */
struct dotr_practice_actor_layer;
int dotr_campaign_tint_prepare_leader(dotr_practice_tint_t *tint,
                                     const struct dotr_practice_actor_layer *layer,
                                     void *color_packets, size_t capacity);
int dotr_practice_tint_prepare_actor(dotr_practice_tint_t *tint,
                                     const struct dotr_practice_actor_layer *layer,
                                     void *color_packets, size_t capacity);

/* Render the cropped color on the existing tile-major profile before
 * recording the display bank. The previous render must have a matching
 * COMPLETE receipt before global fog is changed. The SDK owns the copy
 * of color packets after submission. Captured targets may share the color
 * scratch when submitted in series. Retry the held ticket if pending. */
int dotr_practice_tint_render(dotr_practice_tint_t *tint,
                              const pvr_render_ticket_t *preceding);

/* Resolve actor and leader RTTs over the captured silhouette. */
int dotr_practice_tint_append(const dotr_practice_tint_t *tint,
                              dotr_field_packet_buffer_t *ordered_field);

/* Retire only when this bank has no further replay or sampling. close
 * releases the RGB565 surface. An uncertain RTT keeps its custody. */
int dotr_practice_tint_retire(dotr_practice_tint_t *tint, bool close);

#endif
