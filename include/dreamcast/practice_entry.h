#ifndef DOTR_PRACTICE_ENTRY_H
#define DOTR_PRACTICE_ENTRY_H

/* Called after the authored transition reaches black and before mode setup. */
int dotr_first_practice_enter(void);
int dotr_first_practice_leave(void);

/* Mode-1 after-draw state for the original startup fade and unsupported
 * dialog/join producers. Alpha is the original GS 0..128 rate. */
typedef struct {
    unsigned fade, message, brightness;
    int x, y;
} dotr_practice_after_t;
int dotr_first_practice_after(dotr_practice_after_t *frame);

#endif
