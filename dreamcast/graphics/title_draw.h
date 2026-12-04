#ifndef DOTR_TITLE_DRAW_H
#define DOTR_TITLE_DRAW_H

#include "title_assets.h"

#include "dreamcast/title.h"

typedef struct {
    const dotr_title_assets_t *owner;
    uint64_t generation;
    unsigned pulse_bank;
    dotr_title_state_t state;
    bool valid, pulse_valid, menu;
    size_t before_bytes, after_bytes;
    _Alignas(32) pvr_poly_hdr_t headers[10];
    _Alignas(32) uint8_t before[2240], after[1440];
} dotr_title_draw_t;

/* Prepare on a drained display. Grant the pulse an exclusive PAL8 bank in
 * addition to the two title banks. A successful prepare pins assets; record
 * their successful finish ticket or keep them pinned on uncertain submission. */
int dotr_title_draw_prepare(dotr_title_draw_t *draw, dotr_title_assets_t *assets,
                            uint32_t medium, unsigned pulse_bank, const dotr_title_state_t *state);
/* Emit inside the scene's ordered TR list. The model owner draws both roses
 * with its current game pose, at the selected row, between labels and border. */
typedef int (*dotr_title_roses_t)(void *context, unsigned selected);
int dotr_title_draw_emit(const dotr_title_draw_t *draw, dotr_title_roses_t roses, void *context);

#endif
