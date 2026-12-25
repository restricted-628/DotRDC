#ifndef DOTR_CAMPAIGN_CLOCK_H
#define DOTR_CAMPAIGN_CLOCK_H
#include <stdint.h>

typedef struct {
    uint32_t refresh;
    int event;
    unsigned half;
} dotr_campaign_clock_t;

/* One sample per campaign update. Keep the odd refresh on 3-field
 * frames. Never replay a controller edge, effect, dialogue or cue. */
static inline unsigned dotr_campaign_sample(dotr_campaign_clock_t *clock,
                                            uint32_t now, int event) {
    uint32_t delta = now - clock->refresh;
    clock->refresh = now;
    if(clock->event != event || delta > 60 || delta < 2 ||
       (event != 0x2724 && event != 0x2738 && event != 0x2739 && event != 0x2742)) {
        clock->event = event;
        clock->half = 0;
        return 1;
    }
    /* A slow frame should not drop back to a single tick. Permit bounded
     * catch-up but never advance an entire animation after a loading gap. */
    if(delta > 8) delta = 8;
    delta += clock->half;
    clock->half = delta & 1;
    return delta / 2;
}

/* Only the descending shot uses the leftover half tick. Keep the event
 * thresholds and the effect clocks on their authored integer steps. */
static inline int dotr_stone_zoom_sample(int zoom, unsigned half) {
    return half ? (zoom > 8 ? zoom - 8 : 0) : zoom;
}

static inline int16_t dotr_stone_spin_sample(int spin, unsigned half) {
    return (int16_t)(spin - (int)half * 0x180);
}

/* Only the opening pair consume these negative draw codes. Keep the
 * scheduler's ordinary -1, no-load -2 and reload -3 semantics intact. */
static inline int dotr_opening_draw_code(int code, unsigned ticks) {
    return code == -1 && ticks >= 2 && ticks <= 4 ? -2 - (int)ticks : code;
}

static inline unsigned dotr_opening_draw_ticks(int code) {
    return code >= -6 && code <= -4 ? (unsigned)(-2 - code) : 1;
}

#ifdef DOTR_DREAMCAST_GAME
extern int dotr_campaign_visual_ticks;
extern unsigned dotr_stone_half;
#else
#define dotr_campaign_visual_ticks 1
#define dotr_stone_half 0u
#endif
#endif
