#ifndef DOTR_BATTLE_STAGE_H
#define DOTR_BATTLE_STAGE_H

/* The caller owns the applied view and model leases. Consume each placement
 * synchronously: sea parts sample a temporary motion frame. Shadow and mirror
 * requests are ordered draws, not ordinary model submissions. Never tick the
 * stage a second time when replaying a frame or recovering from a refusal. */
typedef enum {
    DOTR_STAGE_MODEL, DOTR_STAGE_SHADOW, DOTR_STAGE_MIRROR
} dotr_stage_kind_t;

/* One reflected view, then five horizontally reversed samples. The first
 * model is the water mask; the last uses the reflected sky light. The
 * middle actors clear tint and replace intensity only for alpha != 128. */
typedef struct {
    float eye[4], direction[4], light[3];
    int roll;
    unsigned count, slots[5];
    unsigned char actor_alpha[2];
    struct { int x_offset, bottom_offset, opacity; } layer[5];
} dotr_battle_mirror_t;

/* Called once at the water request. 1 visible, 0 back-facing, <0 error.
 * Offsets are native scene pixels, opacity uses the game's 0..128 scale. */
int dotr_battle_capture_mirror(dotr_battle_mirror_t *out);

/* Visible model slots in battle order (near, far), or -1 for a missing
 * side. Resolve from the current units, not from the two deck leaders. */
int dotr_battle_actor_slots(int slots[2]);

typedef struct {
    dotr_stage_kind_t kind;
    unsigned slot;
    const float *position, *scale; /* optional XYZ */
    const int *rotation;          /* optional XYZ */
    float plane, distance;        /* shadow receiver */
    const dotr_battle_mirror_t *mirror; /* scene visitor only, copy before returning */
} dotr_stage_draw_t;

typedef int (*dotr_stage_visit_t)(void *context, const dotr_stage_draw_t *draw);
int dotr_battle_capture_stage(dotr_stage_visit_t visit, void *context);

#endif
