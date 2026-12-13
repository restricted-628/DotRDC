#ifndef DOTR_BATTLE_STAGE_H
#define DOTR_BATTLE_STAGE_H

/* The caller owns the applied view and model leases. Consume each placement
 * synchronously: sea parts sample a temporary motion frame. Shadow and mirror
 * requests are ordered draws, not ordinary model submissions. Never tick the
 * stage a second time when replaying a frame or recovering from a refusal. */
typedef enum {
    DOTR_STAGE_MODEL, DOTR_STAGE_SHADOW, DOTR_STAGE_MIRROR
} dotr_stage_kind_t;

typedef struct {
    dotr_stage_kind_t kind;
    unsigned slot;
    const float *position, *scale; /* optional XYZ */
    const int *rotation;          /* optional XYZ */
    float plane, distance;        /* shadow receiver */
} dotr_stage_draw_t;

typedef int (*dotr_stage_visit_t)(void *context, const dotr_stage_draw_t *draw);
int dotr_battle_capture_stage(dotr_stage_visit_t visit, void *context);

#endif
