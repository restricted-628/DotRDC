#ifndef DOTR_MODEL_SHOT_VIEW_H
#define DOTR_MODEL_SHOT_VIEW_H

#include <stddef.h>
#include <stdint.h>
#include "common.h"

/* The authored RhView snapshot copied by the model-shot callbacks. */
typedef struct {
    _Alignas(16) float matrix[16];
    float target[4];
    float eye[4];
    uint32_t controls[12];
} dotr_model_shot_view_t;

_Static_assert(sizeof(dotr_model_shot_view_t) == 0x90, "RhView snapshot size");
_Static_assert(_Alignof(dotr_model_shot_view_t) == 16, "RhView copy alignment");
_Static_assert(offsetof(dotr_model_shot_view_t, target) == 0x40, "RhView target");
_Static_assert(offsetof(dotr_model_shot_view_t, eye) == 0x50, "RhView eye");
_Static_assert(offsetof(dotr_model_shot_view_t, controls) == 0x60, "RhView controls");

static inline __attribute__((always_inline)) void dotr_rhview_begin_model_shot(dotr_model_shot_view_t *saved,
                                               int32_t distance) {
    RhView_GetCurView(saved);
    dotr_model_shot_view_t shot = *saved;
    shot.target[0] = 0.0f;
    shot.target[1] = 50.0f;
    shot.target[2] = 0.0f;
    shot.target[3] = 1.0f;
    shot.eye[0] = 0.0f;
    shot.eye[1] = 0.0f;
    shot.eye[2] = -1.0f * (float)distance;
    shot.eye[3] = 1.0f;
    RhView_Modify(&shot);
}

static inline __attribute__((always_inline)) void dotr_rhview_end_model_shot(dotr_model_shot_view_t *saved) {
    RhView_Modify(saved);
}

#endif
