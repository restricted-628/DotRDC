#ifndef DOTR_EFFECT_OVERLAY_H
#define DOTR_EFFECT_OVERLAY_H
#include <stdbool.h>
bool effect_overlays_init(void);
int effect_overlays_selftest(void);
/* Main-thread-only effects: no fibers, asynchronous callbacks or escaped data. */
#endif
