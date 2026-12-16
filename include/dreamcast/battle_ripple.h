#ifndef DOTR_BATTLE_RIPPLE_H
#define DOTR_BATTLE_RIPPLE_H
#include <stdint.h>

/* Synchronous only: the caller reuses the grid and corner arrays on
 * the next burst. Colors retain their original 128 = unity scale. */
enum { DOTR_RIPPLE_PUFF = 1, DOTR_RIPPLE_SPARK, DOTR_RIPPLE_DARK };
#define DOTR_RIPPLE_RGBA(r,g,b,a) \
    ((uint32_t)(r) | (uint32_t)(g)<<8 | (uint32_t)(b)<<16 | (uint32_t)(a)<<24)
void dotr_ripple_grid(const void *points, const void *matrix, float scroll, uint32_t color);
void dotr_ripple_sprite(const void *corners, const void *matrix, unsigned x, unsigned y,
                        unsigned material, uint32_t color);
#endif
