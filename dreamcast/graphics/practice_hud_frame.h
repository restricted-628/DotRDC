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
    size_t preview_at;
    bool visible, layers_recorded, ready;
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

/* Finish after all other layers, so the preview can use the remaining
 * bank budget without displacing authored text or advancing it twice. */
int dotr_practice_hud_frame_prepare(dotr_practice_hud_frame_t *frame,
                                    const pvr_render_ticket_t *preceding,
                                    const uint8_t fog[4], dotr_field_packet_buffer_t *ordered_ui);

/* Record the window layers in their authored order. Selecting the
 * complete window media also records banners, guides, help and hand marks. */
int dotr_practice_hud_frame_append(dotr_practice_hud_frame_t *frame,
                                   dotr_field_packet_buffer_t *ordered_ui);

/* Activate the shared palette generation before the first sampled pass.
 * The main window and the leader bases have the same last consumer. */
int dotr_practice_hud_frame_activate(const dotr_practice_hud_frame_t *frame);

/* After display COMPLETE and replay retirement, release preview and
 * window custody. The surrounding stage generation is released by its
 * owner only after this succeeds. */
int dotr_practice_hud_frame_retire(dotr_practice_hud_frame_t *frame, bool close);

#endif
