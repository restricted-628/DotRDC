#ifndef DOTR_PRACTICE_FIELD_PREVIEW_H
#define DOTR_PRACTICE_FIELD_PREVIEW_H

#include "duel_player_panel_draw.h"
#include "practice_scene_owner.h"

typedef struct {
    const void *packets, *cutout;
    size_t bytes, cutout_bytes;
    uint32_t background, stage_generation;
    uint8_t slide, fog_rgba[4];
    bool left;
} dotr_practice_preview_capture_t;

typedef struct {
    pvr_txr_surface_t surface;
    pvr_poly_hdr_t composite;
    pvr_render_ticket_t ticket;
    int failure;
    unsigned state;
    uint32_t stage_generation, issued_ms;
} dotr_practice_preview_t;

/* Call once after the window capture, while stage and HUD source loans
 * remain held. The caller owns the disjoint aligned packet scratch.
 * Supply the cutout buffer for terrain with punch-through strips. */
int dotr_practice_preview_capture(dotr_practice_preview_t *preview,
                                   const dotr_practice_scene_frame_t *stage,
                                   const dotr_duel_player_panels_t *hud,
                                   dotr_practice_model_work_t *work, void *packets,
                                   size_t capacity, void *cutout, size_t cutout_capacity,
                                   dotr_practice_preview_capture_t *out);

/* One zero-initialized target per replayable bank. Submit before the
 * display scene, when the frame is first shown. Retry -EAGAIN on the
 * held draw and require matching RTT COMPLETE before sampling. Replaying that bank keeps the same pixels.
 * Supply the preceding render ticket unless all previous renders have
 * retired. The scene owner then applies its own vertex fog. */
int dotr_practice_preview_render(dotr_practice_preview_t *preview,
                                  const dotr_practice_preview_capture_t *capture,
                                  const pvr_render_ticket_t *preceding);

/* Build the ordered UI sprite after preview_render succeeds. Keep the pixels through all
 * replays and the last display sampling ticket. */
int dotr_practice_preview_append(const dotr_practice_preview_t *preview,
                                  const dotr_practice_preview_capture_t *capture,
                                  void *packets, size_t capacity, size_t *written);

/* Append once to a disjoint retained UI bank for submission at the panel boundary.
 * Use the world pass when possible; otherwise resolve the private RTT.
 * A pending return leaves UI unchanged. */
int dotr_practice_preview_finish(dotr_practice_preview_t *preview,
                                 const dotr_practice_preview_capture_t *capture,
                                 const uint8_t fog[4], const pvr_poly_hdr_t *solid,
                                 const pvr_render_ticket_t *preceding,
                                 dotr_field_packet_buffer_t *ui);

/* After the frame can no longer replay and all sampling has retired,
 * return its target for reuse. Closing also frees the one owned surface.
 * Uncertain RTT submission keeps its target and its asset custody. */
int dotr_practice_preview_retire(dotr_practice_preview_t *preview, bool close);

#endif
