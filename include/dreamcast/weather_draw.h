#ifndef DOTR_WEATHER_DRAW_H
#define DOTR_WEATHER_DRAW_H
#include <stdint.h>

/* Synchronous world-space strips. A rain wave has ten inner/outer
 * pairs. A dome band runs from the higher latitude down to the lower. */
typedef struct { float x,y,z,w; } dotr_weather_point_t;
typedef struct { uint8_t r,g,b,first,last; } dotr_weather_tint_t;
void dotr_practice_c020_drop(const dotr_weather_point_t ends[2], const dotr_weather_tint_t *tint);
void dotr_practice_c020_wave(const dotr_weather_point_t pairs[20], const dotr_weather_tint_t *tint);
void dotr_practice_c034_light(const float matrix[16], const dotr_weather_point_t upper[19],
                              const dotr_weather_point_t lower[19], const dotr_weather_tint_t *tint,
                              unsigned layers);
#endif
