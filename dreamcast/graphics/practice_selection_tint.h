#ifndef DOTR_PRACTICE_SELECTION_TINT_H
#define DOTR_PRACTICE_SELECTION_TINT_H

#include "practice_opaque_stage.h"

typedef struct {
    pvr_txr_surface_t target;
    pvr_render_ticket_t ticket;
    const void *coverage;
    void *color_packets;
    size_t bytes;
    unsigned x, y, width, height, phase;
    uint32_t additive_rgb;
    uint8_t fog[3];
    bool snapshot;
    uint8_t fade_alpha; /* nonzero only for a partially visible map leader */
    int failure;
} dotr_practice_tint_t;

/* Untinted opaque model snapshot. Same crop, visibility and tracked RTT
 * lifetime as the selected actor, without the additive pass. */
int dotr_practice_tint_prepare_snapshot(dotr_practice_tint_t *tint,
    const dotr_field_packet_buffer_t *coverage, const uint8_t fog[4],
    void *color_packets, size_t capacity);

/* Borrow the selected tile's already projected opaque packets. The color
 * packet buffer is private workspace of at least tile->model_bytes.
 * The selected model remains held through RTT and the eventual bank's
 * last sampling ticket. Every verified practice terrain uses opaque strips.
 * Return zero when the selected composite is empty. */
int dotr_practice_tint_prepare(dotr_practice_tint_t *tint,
                               const dotr_practice_selected_tile_t *tile,
                               const uint8_t fog[4], void *color_packets, size_t capacity);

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

/* Replace color over the original triangle silhouette at the authored
 * fixed depth. Append to the start of the ordered field pass. */
int dotr_practice_tint_append(const dotr_practice_tint_t *tint,
                              dotr_field_packet_buffer_t *ordered_field);

/* Retire only when this bank has no further replay or sampling. close
 * releases the RGB565 surface. An uncertain RTT keeps its custody. */
int dotr_practice_tint_retire(dotr_practice_tint_t *tint, bool close);

#endif
