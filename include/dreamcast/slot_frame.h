#ifndef DOTR_SLOT_FRAME_H
#define DOTR_SLOT_FRAME_H

#include <stdint.h>

/* Game coordinates (640x448), texture rows in the 128-square card face.
 * A zero height is fully clipped. No texture pointers survive a frame. */
typedef struct {
    uint16_t card, y;
    uint8_t height, top, bottom;
} dotr_slot_card_t;

typedef struct {
    dotr_slot_card_t cards[4];
    uint16_t angle;
    uint8_t spinning;
} dotr_slot_reel_t;

typedef struct {
    float x, y, radius;
    uint8_t red, green, blue, alpha;
    uint8_t edge_red, edge_green, edge_blue, divisions;
    uint8_t foreground;
} dotr_slot_flare_t;

typedef struct {
    dotr_slot_reel_t reels[3];
    dotr_slot_flare_t flares[3]; /* divisions == 0 means inactive */
    uint16_t tick;
    uint16_t reward;
    uint8_t dialog; /* 12 regular, 13 fever, 0 closed */
    uint8_t state, available, possible, flashing;
    uint8_t lines[5], cells[3][3]; /* pre-decrement lamp indices */
} dotr_slot_frame_t;

/* One call per authored mode-15 draw after Act. Replay the caller-owned
 * result on media or render retries; capture advances rewards and timers. */
int dotr_slot_capture(dotr_slot_frame_t *out);

#endif
