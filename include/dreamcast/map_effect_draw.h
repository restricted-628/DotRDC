#ifndef DOTR_MAP_EFFECT_DRAW_H
#define DOTR_MAP_EFFECT_DRAW_H

/* Call synchronously inside the matching campaign slot. The presenter
 * consumes the transforms before returning; it never keeps module pointers. */
void dotr_map_c402_mote(const float matrix[4][4], float cx, float cy, int radius,
                        unsigned cell, unsigned gray, unsigned alpha);
void dotr_map_c403_wake(const float matrix[4][4], const void *ring, const float s[17],
                        unsigned alpha);
void dotr_map_c404_glow(const float matrix[4][4], const void *corners, unsigned cell,
                        unsigned alpha);

#endif
