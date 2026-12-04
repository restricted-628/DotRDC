#ifndef DOTR_DC_MARKER_H
#define DOTR_DC_MARKER_H

/* C606, C607 and C608 have the same five-word state but distinct local
 * vertex tables. These are game entry points, not a module loader. */
typedef struct {
    int w0, w4, w8, wC, timer;
} dotr_marker_state;

int dotr_c606_step(dotr_marker_state *, int mode);
int dotr_c607_step(dotr_marker_state *, int mode);
int dotr_c608_step(dotr_marker_state *, int mode);

#endif
