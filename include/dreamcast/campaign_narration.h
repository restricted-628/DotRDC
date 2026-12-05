#ifndef DOTR_CAMPAIGN_NARRATION_H
#define DOTR_CAMPAIGN_NARRATION_H

#include <stdbool.h>
#include <stdint.h>

enum { DOTR_NARRATION_PLATES = 5 };

typedef struct {
    int16_t tick[DOTR_NARRATION_PLATES];
    bool visible, finished;
} dotr_campaign_narration_frame_t;

/* Read after the authored window registration and before the text draw
 * advances the counters. The snapshot is immutable across render retries. */
void dotr_campaign_narration_capture(dotr_campaign_narration_frame_t *out);

#endif
