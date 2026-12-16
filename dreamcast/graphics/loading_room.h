#ifndef DOTR_LOADING_ROOM_H
#define DOTR_LOADING_ROOM_H
#include "dreamcast/loading.h"
#include <dc/pvr.h>

/* Direct frames can present without allocating the feedback target. */
bool dotr_loading_has_feedback(const dotr_loading_frame_t *frame);

/* The display owns scanout. The loading owner must drain every use of it
 * before returning from close, including a submitted feedback pass. */
int dotr_loading_room_present(const dotr_loading_frame_t *frame, pvr_ptr_t scanout,
                              pvr_render_ticket_t *ticket);
int dotr_loading_room_retire(void);
int dotr_loading_room_close(void);
/* Call during display shutdown after the loading room has drained. */
int dotr_loading_atlas_close(void);
#endif
