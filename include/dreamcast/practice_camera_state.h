#ifndef DOTR_PRACTICE_CAMERA_STATE_H
#define DOTR_PRACTICE_CAMERA_STATE_H

#include "dreamcast/model_view.h"

/* Field and actor projection use the same applied view. */
typedef dotr_model_view_t dotr_practice_camera_state_t;

int dotr_rhview_capture_practice(dotr_practice_camera_state_t *out);

#endif
