#ifndef DOTR_PRACTICE_HUD_FRAME_H
#define DOTR_PRACTICE_HUD_FRAME_H

#include "duel_window_media.h"
#include "practice_field_preview.h"

typedef struct {
    dotr_duel_window_media_t *windows;
    dotr_duel_panel_frame_t media;
    dotr_duel_player_panels_t panels;
    dotr_practice_preview_t preview;
    dotr_practice_preview_capture_t view;
    bool visible, ready;
} dotr_practice_hud_frame_t;

/* Hold one window generation for the whole recorded bank, including
 * the leader-base layer even while the window is hidden. Capture the
 * source slide and terrain preview exactly once for this game draw. */
int dotr_practice_hud_frame_capture(dotr_practice_hud_frame_t *frame,
                                    dotr_duel_window_media_t *windows, uint32_t medium,
                                    const dotr_practice_scene_frame_t *scene,
                                    dotr_practice_model_work_t *work,
                                    void *preview_op, size_t preview_op_bytes,
                                    void *preview_pt, size_t preview_pt_bytes);

/* Service the existing preview RTT during frame preparation. A retry
 * uses the same snapshot. The complete stage and its asset generation
 * must remain borrowed by the caller. */
int dotr_practice_hud_frame_prepare(dotr_practice_hud_frame_t *frame,
                                    const pvr_render_ticket_t *preceding);

/* Record the backdrop and player panels, then the preview texture.
 * Append card info, command/field guide, help and hand marks in the
 * original order using the same exposed snapshot and materials. */
int dotr_practice_hud_frame_append(const dotr_practice_hud_frame_t *frame,
                                   dotr_field_packet_buffer_t *ordered_ui);

/* Activate the shared palette generation before the first sampled pass.
 * The main window and the leader bases have the same last consumer. */
int dotr_practice_hud_frame_activate(const dotr_practice_hud_frame_t *frame);

/* After display COMPLETE and replay retirement, release preview and
 * window custody. The surrounding stage generation is released by its
 * owner only after this succeeds. */
int dotr_practice_hud_frame_retire(dotr_practice_hud_frame_t *frame, bool close);

#endif
