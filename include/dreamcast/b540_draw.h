#ifndef DOTR_B540_DRAW_H
#define DOTR_B540_DRAW_H

#include <stdint.h>

/* Module-to-resident interface. Geometry, not a GS packet or OT address. */
int dotr_b540_record_spot(uint32_t flags, int count, int height, float radius,
                          unsigned r, unsigned g, unsigned b, unsigned gain,
                          const float matrix[16]);
#endif
