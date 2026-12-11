#ifndef DOTR_PRACTICE_STAGE_FRAME_H
#define DOTR_PRACTICE_STAGE_FRAME_H

#include "native_world.h"
#include "practice_scene_owner.h"
#include "practice_selection_tint.h"

enum { DOTR_PRACTICE_STAGE_SPANS = DOTR_WORLD_ORDERED_UI };

typedef struct {
    dotr_practice_tint_t tint;
    dotr_practice_base_loan_t base;
    dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS];
    size_t tint_offset;
    uint32_t generation;
    uint8_t fog_rgba[4];
    bool base_fog, after_stage, ready;
} dotr_practice_stage_frame_t;

/* Capture the native stage portion of a pending bank once, with the view
 * already applied. Borrow the scene generation and four disjoint, aligned
 * packet buffers through all sampling. The extra color workspace serves
 * the cropped RTT and can be reused after finish. No display bank is
 * published until finish transfers all four extents together. */
int dotr_practice_stage_frame_capture(dotr_practice_stage_frame_t *frame,
                                      const dotr_practice_scene_frame_t *scene,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS],
                                      void *color_packets, size_t color_capacity);

/* Split at the original ModeDraw call. Capture the panel while the
 * base stage and its selection are held, then capture walls and marks. */
int dotr_practice_stage_frame_capture_base(dotr_practice_stage_frame_t *frame,
                                           const dotr_practice_scene_frame_t *scene,
                                           const dotr_practice_draw_view_t *view,
                                           dotr_practice_model_work_t *work,
                                           const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS],
                                           void *color_packets, size_t color_capacity);
int dotr_practice_stage_frame_capture_after(dotr_practice_stage_frame_t *frame,
                                            const dotr_practice_scene_frame_t *scene,
                                            const dotr_practice_draw_view_t *view,
                                            dotr_practice_model_work_t *work);

/* Continue the same capture after any pending tint RTT. Call on the
 * prepare path. The caller applies fog_rgba before the display scene. */
int dotr_practice_stage_frame_finish(dotr_practice_stage_frame_t *frame,
                                     const pvr_render_ticket_t *preceding,
                                     dotr_world_span_t out[DOTR_PRACTICE_STAGE_SPANS]);

/* The caller retires the entire display bank first, then releases this
 * stage and finally the borrowed practice scene generation. */
int dotr_practice_stage_frame_retire(dotr_practice_stage_frame_t *frame, bool close);

#endif
