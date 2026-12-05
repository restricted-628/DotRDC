#ifndef DOTR_CAMPAIGN_STARTER_STATS_H
#define DOTR_CAMPAIGN_STARTER_STATS_H

#include "dreamcast/campaign_window.h"

#include <stdbool.h>

enum {
    DOTR_STARTER_STAT_ICONS = 4,
    DOTR_STARTER_DECKS = 17,
};

typedef enum {
    DOTR_STARTER_CONFIRM,
    DOTR_STARTER_GUIDANCE,
    DOTR_STARTER_AVERAGE,
    DOTR_STARTER_SUMMON_LEVEL,
    DOTR_STARTER_ATTRIBUTES,
    DOTR_STARTER_RACES,
    DOTR_STARTER_LEADER,
} dotr_campaign_starter_text_t;

typedef struct {
    uint16_t row, score;
    uint8_t slot, deck, progress, turn;
    uint8_t attributes[DOTR_STARTER_STAT_ICONS], types[DOTR_STARTER_STAT_ICONS];
    bool visible;
} dotr_campaign_starter_stats_t;

typedef struct {
    dotr_campaign_ui_sink_t ui;
    int (*start)(void *user, int x, int y);
    int (*text)(void *user, dotr_campaign_starter_text_t role, unsigned card, int x, int y);
    int (*digit)(void *user, unsigned column, unsigned row, int x, int y);
} dotr_campaign_starter_stats_sink_t;

/* Event 0x2756 only. Call at the event-window position of ModeDraw, before
 * the card carousel capture. Each capture advances the original clock once. */
int dotr_campaign_starter_stats_capture(dotr_campaign_starter_stats_t *out);
int dotr_campaign_starter_stats_emit(const dotr_campaign_starter_stats_sink_t *sink,
                                    const dotr_campaign_starter_stats_t *frame);

#endif
