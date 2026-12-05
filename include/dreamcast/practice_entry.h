#ifndef DOTR_PRACTICE_ENTRY_H
#define DOTR_PRACTICE_ENTRY_H

/* Called after the authored transition reaches black and before mode setup. */
int dotr_first_practice_enter(void);
int dotr_first_practice_leave(void);

/* Mode-1 after-draw state. Alpha is the original GS 0..128 rate. */
typedef enum {
    DOTR_PRACTICE_NO_DIALOG,
    DOTR_PRACTICE_TUTORIAL,
    DOTR_PRACTICE_CARD_NAME,
} dotr_practice_dialog_t;
typedef struct {
    unsigned fade, message, brightness;
    int x, y;
    dotr_practice_dialog_t dialog;
    int hand_x, hand_y;
    unsigned hand_angle;
    unsigned hand_visible;
} dotr_practice_after_t;
int dotr_first_practice_after(dotr_practice_after_t *frame);

#endif
