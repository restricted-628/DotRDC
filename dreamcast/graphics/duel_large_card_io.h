#ifndef DOTR_DUEL_LARGE_CARD_IO_H
#define DOTR_DUEL_LARGE_CARD_IO_H

#include <stdbool.h>

#include "duel_large_card_canvas.h"
#include "model_range.h"

typedef enum {
    DOTR_LARGE_CARD_PALETTE,
    DOTR_LARGE_CARD_SKIN,
    DOTR_LARGE_CARD_BADGES,
    DOTR_LARGE_CARD_DIGITS,
    DOTR_LARGE_CARD_NAME,
} dotr_duel_large_card_read_kind_t;

typedef struct {
    uint16_t range, first_row, rows, name_width;
    dotr_duel_large_card_read_kind_t kind;
} dotr_duel_large_card_read_t;

enum { DOTR_LARGE_CARD_MAX_READS = 7 };

typedef struct {
    dotr_duel_large_card_read_t reads[DOTR_LARGE_CARD_MAX_READS];
    unsigned count;
} dotr_duel_large_card_plan_t;

/* Return the source frame role, including the separately admitted backs. */
int dotr_duel_large_card_role(const dotr_duel_card_material_t *material, bool campaign_backs);

/* Resolve a captured material once. Only select the category-9 backs
 * while the authored set-16 identity is held. A plan has no device state. */
int dotr_duel_large_card_plan(const dotr_duel_card_material_t *material, bool campaign_backs,
                              dotr_duel_large_card_plan_t *out);

/* One caller-owned aligned scratch serves all planned reads. Use the
 * reader's verified acquire/release before advancing the plan. */
int dotr_duel_large_card_begin(dotr_model_reader_t *reader, const dotr_duel_large_card_plan_t *plan,
                               unsigned read, void *scratch, size_t capacity,
                               dotr_model_verify_t verify, uint32_t *generation);

#endif
