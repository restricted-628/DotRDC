#ifndef DOTR_C500_DRAW_H
#define DOTR_C500_DRAW_H

#include <stdint.h>

/* Consumes the color before returning to the current overlay invocation. */
void dotr_practice_c500_flash(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha);

#endif
