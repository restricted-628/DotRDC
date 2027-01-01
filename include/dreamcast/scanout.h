#ifndef DOTR_DREAMCAST_SCANOUT_H
#define DOTR_DREAMCAST_SCANOUT_H

/* Logical viewport, centered within a 640 x 480 output. */
enum { DOTR_GAME_WIDTH = 640, DOTR_GAME_HEIGHT = 448 };
void dotr_wait_vblank(void);
int dotr_display_close(void);
/* Game-thread close returns 1 when released, 0 while retiring, negative on error. */
int dotr_display_close_status(void);
int dotr_card_service_ready(void);
int dotr_stop_screen(void);

#endif
