#ifndef DOTR_TRADE_FRAME_H
#define DOTR_TRADE_FRAME_H

#include <stdbool.h>
#include <stdint.h>
#include "dreamcast/deck_frame.h"

typedef struct {
    uint8_t row, group;
    bool cursor, list, has_card, show_hints, shortcuts;
} dotr_trade_controls_t;

typedef struct {
    uint32_t depth;
    dotr_trade_controls_t ports[2];
} dotr_trade_prompts_t;

/* Snapshot after the per-port handlers. No list pointers survive a resort. */
int dotr_trade_prompts_capture(dotr_trade_prompts_t *out);

typedef struct {
    uint16_t card; /* 999 is an empty row */
    uint8_t offered, available;
    bool is_new, full;
    int16_t rank; /* 14-bit leader rank or -1 */
} dotr_trade_row_t;

typedef struct {
    dotr_trade_row_t rows[5];
    uint16_t first, count, offered_total, bag_total;
    int16_t detail_x;
    uint8_t sort[3], detail_alpha;
    bool ready;
} dotr_trade_list_t;

typedef struct {
    dotr_trade_prompts_t prompts;
    dotr_trade_list_t lists[2];
    bool exit, confirm, notice, selection;
} dotr_trade_frame_t;

int dotr_trade_capture(dotr_trade_frame_t *out);
/* Called in the same acquisition, before any subsequent sort or game tick. */
int dotr_trade_cards(const dotr_trade_frame_t *frame,dotr_deck_frame_t panes[2]);

#endif
