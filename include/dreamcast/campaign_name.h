#ifndef DOTR_CAMPAIGN_NAME_H
#define DOTR_CAMPAIGN_NAME_H

#include <stdbool.h>
#include <stdint.h>

enum {
    DOTR_NAME_TABLES = 3,
    DOTR_NAME_ROWS = 6,
    DOTR_NAME_COLUMNS = 15,
    DOTR_NAME_LIMIT = 12,
};

typedef struct {
    uint8_t table, column, row;
} dotr_name_letter_t;

typedef struct {
    dotr_name_letter_t letters[DOTR_NAME_LIMIT], flying;
    uint8_t length, flight, blink_alpha, column, row, table;
    uint8_t background_open, content_open;
    int8_t table_slide;
    bool visible, turning, typing;
} dotr_campaign_name_frame_t;

/* Call at the authored 0x2738 event-window draw, once per game frame.
 * Capture the result before acquiring assets. Replay the same frame on retry. */
int dotr_campaign_name_capture(dotr_campaign_name_frame_t *out);

#endif
