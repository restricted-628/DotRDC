#ifndef DOTR_FIELD_GLOW_H
#define DOTR_FIELD_GLOW_H
#include <stdint.h>
/* The four points are XYZW source rows. Synchronously copied, never borrowed. */
void dotr_practice_field_glow_frame(int *flags, const uint8_t bgra[4], float height,
                                    const void *points, const float matrix[16]);
void dotr_practice_field_glow_flash(uint8_t red,uint8_t green,uint8_t blue,uint8_t alpha);
#endif
