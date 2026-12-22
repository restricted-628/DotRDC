#ifndef DOTR_C611_DRAW_H
#define DOTR_C611_DRAW_H
#include <stdint.h>

/* Synchronous call during the verified member invocation. None of the
 * borrowed pointers may escape into a replay bank. Slash points are in
 * object-rotated coordinates; wave points lie in their own view's XY plane. */
typedef struct {
    const void *slash_view, *wave_view;
    const int8_t *table;
    float slash[4][4];
    float size, amplitude;
    unsigned phase, frame;
    uint8_t red, green, blue, slash_gain, wave_gain, flash;
} dotr_c611_draw_t;
void dotr_practice_c611_frame(const dotr_c611_draw_t *draw);
#endif
