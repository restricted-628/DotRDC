#ifndef DOTR_PRACTICE_STAGE_FRAME_H
#define DOTR_PRACTICE_STAGE_FRAME_H

#include "native_world.h"
#include "practice_scene_owner.h"
#include "practice_selection_tint.h"

enum { DOTR_PRACTICE_STAGE_SPANS = DOTR_WORLD_ORDERED_UI };

typedef struct {
    dotr_practice_base_loan_t base;
    dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS];
    uint32_t generation;
    uint8_t fog_rgba[4];
    bool base_fog, after_stage, ready;
} dotr_practice_stage_frame_t;

/* Capture the native stage portion of a pending bank once, with the view
 * already applied. Borrow the scene generation and four disjoint, aligned
 * packet buffers through all sampling. The selected tile's ordered color
 * is recorded directly from the opaque prefix before the field marks. */
int dotr_practice_stage_frame_capture(dotr_practice_stage_frame_t *frame,
                                      const dotr_practice_scene_frame_t *scene,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS]);

/* Split at the original ModeDraw call. Capture the panel while the
 * base stage and its selection are held, then capture walls and marks. */
int dotr_practice_stage_frame_capture_base(dotr_practice_stage_frame_t *frame,
                                           const dotr_practice_scene_frame_t *scene,
                                           const dotr_practice_draw_view_t *view,
                                           dotr_practice_model_work_t *work,
                                           const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS]);
int dotr_practice_stage_frame_capture_after(dotr_practice_stage_frame_t *frame,
                                            const dotr_practice_scene_frame_t *scene,
                                            const dotr_practice_draw_view_t *view,
                                            dotr_practice_model_work_t *work);

/* Publish all four extents together. Apply fog_rgba before display. */
int dotr_practice_stage_frame_finish(dotr_practice_stage_frame_t *frame,
                                     dotr_world_span_t out[DOTR_PRACTICE_STAGE_SPANS]);

/* After the last stage writer and before emitting any UI, lend one
 * contiguous unused tail to the final pass. Keep reserved join space
 * unavailable until the after-layer writer consumes the joining cards. */
void dotr_practice_stage_lend_ui(const dotr_practice_stage_frame_t *frame,
                                 dotr_field_packet_buffer_t *ui, size_t reserved);

/* The caller retires the entire display bank first, then releases this
 * stage and finally the borrowed practice scene generation. */
int dotr_practice_stage_frame_retire(dotr_practice_stage_frame_t *frame, bool close);

#endif
