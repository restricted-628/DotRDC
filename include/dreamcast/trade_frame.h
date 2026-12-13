#ifndef DOTR_TRADE_FRAME_H
#define DOTR_TRADE_FRAME_H

#include <stdbool.h>
#include <stdint.h>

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

#endif
