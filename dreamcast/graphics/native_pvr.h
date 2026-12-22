#ifndef DOTR_NATIVE_PVR_H
#define DOTR_NATIVE_PVR_H

/* Single ordered layer owners use the configured ordered UI pass when the
 * display selects tile-major rendering. Set RTT background/clip before entry.
 * For the standard profile, keep the existing ordered translucent list. */
void dotr_pvr_prepare_ordered(void);
int dotr_pvr_enter_ordered_pass(void);

#endif
