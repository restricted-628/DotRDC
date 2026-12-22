#ifndef DOTR_GAME_DUEL_WINDOW_ICON_H
#define DOTR_GAME_DUEL_WINDOW_ICON_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int x, y, width, height;
    uint16_t u0, v0, u1, v1;
    uint32_t depth;
    uint8_t slot, intensity, opacity;
} dotr_duel_window_icon_t;

/* Capture the image portion of ExIcon from the real window table. The
 * game supplies its integer sprite origin, with GS offset included.
 * UVs remain original 12.4 fixed point until clipped to the viewport.
 * Background, border and tint are separate ordered contributions. */
int dotr_duel_window_icon_capture(dotr_duel_window_icon_t *out, const void *record,
                                    int x, int y, uint32_t depth, bool shrink,
                                    bool flip_x, bool flip_y, bool bright, uint8_t opacity);

#endif
