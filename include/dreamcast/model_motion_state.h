#ifndef DOTR_MODEL_MOTION_STATE_H
#define DOTR_MODEL_MOTION_STATE_H

#include "dreamcast/model_pose.h"

typedef struct {
    dotr_model_motion_kind_t kind;
    int clip[2];
    float frame[2], weight[2];
} dotr_model_motion_state_t;

/* Use on the same serialized game draw owner as SzModel_Draw_Pipe.
 * Takes the authored clip choice and phase from the bound model slot.
 * Rest pose has kind DOTR_MODEL_REST; an unbound slot returns zero. */
int dotr_szmodel_capture_motion(int slot, dotr_model_motion_state_t *out);

/* Publish the verified clip frame counts for a retained model with no RH0
 * backing. A zero count denotes an absent clip. The slot owner publishes
 * on the game thread before selecting motion and clears with NULL before
 * releasing or replacing the binding. The original slot owns progress. */
int dotr_szmodel_set_retained_motion(int slot, const uint32_t frame_counts[8]);

#endif
