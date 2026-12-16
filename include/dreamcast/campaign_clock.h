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
    if(clock->event != event || delta > 8 || delta < 2 ||
       (event != 0x2724 && event != 0x2738 && event != 0x2739 && event != 0x2742)) {
        clock->event = event;
        clock->half = 0;
        return 1;
    }
    delta += clock->half;
    clock->half = delta & 1;
    return delta / 2;
}

#ifdef DOTR_DREAMCAST_GAME
extern int dotr_campaign_visual_ticks;
#else
#define dotr_campaign_visual_ticks 1
#endif
#endif
