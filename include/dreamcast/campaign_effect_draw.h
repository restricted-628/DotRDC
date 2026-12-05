#ifndef DOTR_CAMPAIGN_EFFECT_DRAW_H
#define DOTR_CAMPAIGN_EFFECT_DRAW_H

/* The native mode-11 renderer is the only caller. It must have selected
 * the matching native C400/C401 packages and hold their sample assets.
 * Callbacks record packets only; they must not change the effect registry.
 * before failure opens no capture. A successful before is always paired
 * with after, even if the overlay thunk fails. The renderer discards the
 * frame on error and must not tick again to retry presenting it. */
typedef struct {
    int (*before)(void *context, unsigned slot, unsigned card);
    int (*after)(void *context, unsigned slot, unsigned card, int invoke_status);
    void *context;
} dotr_campaign_effect_capture_t;

/* Read-only admission for exactly the C400/C401 mode-11 path. */
int dotr_campaign_effects_check(void);
/* Advance the normal group-0 draw once, in the original slot order. */
int dotr_campaign_effects_draw(const dotr_campaign_effect_capture_t *capture);

#endif
