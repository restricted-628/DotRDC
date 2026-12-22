#ifndef DOTR_PRACTICE_WORLD_FRAME_H
#define DOTR_PRACTICE_WORLD_FRAME_H

#include "practice_actor_frame.h"
#include "practice_model_shot.h"
#include "battle_feedback.h"
#include "practice_card_frame.h"
#include "duel_dialog.h"
#include "practice_hud_frame.h"
#include "practice_stage_frame.h"

typedef struct {
    void *packets;
    size_t capacity;
} dotr_practice_frame_buffer_t;

typedef struct {
    dotr_practice_frame_buffer_t lists[DOTR_WORLD_LIST_COUNT];
    dotr_practice_frame_buffer_t tint, preview_opaque, preview_cutout;
    dotr_practice_frame_buffer_t actor_coverage[DOTR_PRACTICE_ACTOR_TINTS];
} dotr_practice_frame_buffers_t;

/* Snapshot and append the selected effect producers while its game
 * inputs are current, before DrawAllCard. Return a terminal error for
 * any active producer the caller cannot render. No TA submission here. */
typedef int (*dotr_practice_frame_effects_t)(void *context,
                                          const dotr_practice_scene_frame_t *scene,
                                          const dotr_practice_draw_view_t *view,
                                          dotr_practice_model_work_t *work,
                                          dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS],
                                          const uint8_t fog_rgba[4], dotr_duel_effect_cards_t *anchors,
                                          dotr_duel_effect_palette_t *palette, dotr_field_history_t *history,
                                          const dotr_duel_panel_frame_t *media);

typedef struct {
    dotr_practice_after_t capture;
    dotr_picture_frame_t picture;
    dotr_deck_art_t art;
    const dotr_practice_card_frame_t *scratch;
    bool open;
} dotr_practice_dialog_bank_t;

typedef int (*dotr_practice_frame_after_t)(const dotr_practice_dialog_bank_t *dialog,
                                           dotr_field_packet_buffer_t *ui,
                                           const dotr_field_packet_buffer_t *join,
                                           const dotr_duel_panel_materials_t *materials);
typedef struct {
    dotr_practice_scene_owner_t *scene;
    dotr_duel_window_media_t *windows;
    dotr_duel_hand_media_t *cards;
    dotr_practice_card_frame_t *card_scratch;
    dotr_practice_model_work_t *model_scratch;
    dotr_practice_frame_effects_t effects;
    void *effect_context;
    uint32_t medium, back_generation;
    dotr_practice_frame_after_t after;
    const uint32_t *picture_crc;
} dotr_practice_frame_sources_t;

/* A body can take an ordinary shot and a post-processed shot of the
 * same actor plus a separate target shot during the same update. */
enum { DOTR_WORLD_SHOTS = 3 };
typedef struct {
    dotr_practice_stage_frame_t stage;
    struct dotr_battle_world *battle;
    dotr_practice_hud_frame_t hud;
    dotr_duel_effect_palette_t effect_palette;
    dotr_practice_actor_frame_t actors;
    dotr_practice_model_shot_t shot;
    dotr_practice_model_shot_t extra[DOTR_WORLD_SHOTS-1];
    dotr_practice_tint_t matte[DOTR_WORLD_SHOTS];
    dotr_battle_feedback_t feedback;
    dotr_practice_tint_t actor_tint[DOTR_PRACTICE_ACTOR_TINTS];
    size_t actor_offset;
    unsigned next_actor_tint;
    dotr_practice_card_bank_t cards;
    dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT];
    dotr_field_packet_buffer_t ui, join;
    dotr_practice_dialog_bank_t dialog;
    const uint32_t *picture_crc;
    dotr_practice_frame_after_t after;
    dotr_practice_scene_owner_t *scene;
    dotr_practice_card_frame_t *pending_cards;
    uint32_t generation, medium;
    unsigned blur_level;
    int failure;
    bool captured, ready, retiring, reveal_only;
} dotr_practice_world_frame_t;

/* scene_after starts with a full-screen, always-pass black quad only for
 * the lesson camera reveal. Keep its entire tail (including any dialogs).
 * Trim the replay view, not the captured scene or its retirement owners. */
static inline bool dotr_practice_trim_reveal(dotr_practice_world_frame_t *frame, size_t start) {
    if(frame->battle || frame->blur_level || !frame->dialog.capture.turn_reveal ||
       frame->dialog.capture.fade != 128 || start >= frame->ui.bytes)
        return false;
    for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i)
        frame->spans[i] = (dotr_world_span_t){0};
    frame->spans[DOTR_WORLD_ORDERED_UI] = (dotr_world_span_t){
        (const uint8_t *)frame->ui.packets + start, frame->ui.bytes - start
    };
    return true;
}

/* Begin one game-frame snapshot after the current RhView has been applied.
 * A partially captured failure can still hold resources. Call retire
 * before reusing that bank. The five packet ranges are private through
 * the last replay; model and RTT packet scratch serve only this capture. */
int dotr_practice_world_frame_begin(dotr_practice_world_frame_t *frame,
                                     const dotr_practice_frame_sources_t *sources,
                                     const dotr_practice_frame_buffers_t *buffers);

/* Run from the world's prepare hook before publishing any bank. A retry
 * advances its existing card request or RTT ticket. It does not recapture.
 * Prior PVR work must be retired or identified by the supplied ticket. */
int dotr_practice_world_frame_prepare(dotr_practice_world_frame_t *frame,
                                       const dotr_duel_card_skin_view_t backs[2],
                                       const pvr_render_ticket_t *preceding);

/* Main display rendering is replayable. The display owns the returned
 * ticket and retains the frame through its last render COMPLETE. */
int dotr_practice_world_frame_submit(const dotr_practice_world_frame_t *frame,
                                      const dotr_fade_color_t *fades, size_t fade_count,
                                      pvr_render_ticket_t *ticket);

/* Retire an unpublished frame, or a published frame after the display
 * releases it. Optional close also frees idle per-bank RTT surfaces. */
int dotr_practice_world_frame_retire(dotr_practice_world_frame_t *frame, bool close);

#endif
