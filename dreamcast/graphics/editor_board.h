#ifndef DOTR_EDITOR_BOARD_H
#define DOTR_EDITOR_BOARD_H

#include "gallery_bank.h"
#include "practice_stage_frame.h"
#include "practice_field_preview.h"

/* A single scene-thread workspace serves the pending bank. Published banks
 * keep only used spans, the shared base loan and their own preview surface. */
typedef struct dotr_editor_board dotr_editor_board_t;
typedef struct {
    dotr_practice_scene_frame_t scene;
    dotr_practice_stage_frame_t stage;
    dotr_practice_preview_t preview;
    dotr_practice_preview_capture_t piece;
    dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT];
    bool prepared;
} dotr_editor_bank_t;

int dotr_editor_board_open(dotr_editor_board_t **board, uint32_t medium, dotr_model_verify_t verify);
int dotr_editor_board_poll(dotr_editor_board_t *board, uint32_t medium);
int dotr_editor_board_prepare(dotr_editor_board_t *board, dotr_editor_bank_t *bank,
                             dotr_gallery_bank_t *hud, dotr_duel_window_media_t *windows,
                             uint32_t medium);
int dotr_editor_board_capture(dotr_editor_board_t *board, dotr_editor_bank_t *bank,
                             const dotr_gallery_bank_t *hud, void **packets, size_t *bytes);
int dotr_editor_board_submit(const dotr_editor_bank_t *bank, const dotr_fade_color_t *fades,
                            size_t count, pvr_render_ticket_t *ticket);
/* Drop only after the display has stopped replay and finished sampling.
 * On error keep the HUD, bank and scene. Close each bank before the board. */
int dotr_editor_bank_retire(dotr_editor_board_t *board, dotr_editor_bank_t *bank, bool close);
int dotr_editor_board_close(dotr_editor_board_t **board);

#endif
