#ifndef DOTR_STOCK_EFFECT_SOURCE_H
#define DOTR_STOCK_EFFECT_SOURCE_H

#include "dotr_overlay_afs.generated.h"
#include "resident_effect_owner.h"

/* Scene-thread owned. Zero-initialize and keep at a stable address.
 * This owner is the only writer to the SDK slots it creates. */
typedef struct {
    ovl_slot_t *slot;
    const dotr_overlay_afs_member_t *admitted;
    unsigned loans;
} dotr_stock_effect_slot_t;

typedef struct {
    dotr_stock_effect_slot_t slots[DCO_SLOT_COUNT];
} dotr_stock_effect_pool_t;

/* One stable source per resident effect owner. Never copy or reinitialize
 * it with a live loan. Several sources can share the same slot pool. */
typedef struct {
    dotr_effect_provider_t provider;
    dotr_stock_effect_pool_t *pool;
    dotr_stock_effect_slot_t *held_slot;
    uint32_t card;
    ovl_token_t token;
    ovl_view_t view;
} dotr_stock_effect_source_t;

void dotr_stock_effect_source_init(dotr_stock_effect_source_t *source,
                                   dotr_stock_effect_pool_t *pool);

/* Thunk for dotr_effect_owner_invoke. context points to the signed game mode. */
int dotr_stock_effect_call(void *work, const dotr_effect_image_t *image,
                           void *context, int32_t *game_result);

/* Join all game owners before closing the pool; a refusal leaves custody
 * with the pool, and a subsequent retry can finish the remaining slots. */
int dotr_stock_effect_pool_close(dotr_stock_effect_pool_t *pool);

#endif
