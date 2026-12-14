#ifndef DOTR_CAMPAIGN_EFFECT_DRAW_H
#define DOTR_CAMPAIGN_EFFECT_DRAW_H

/* Callbacks use the archive selector. C cards retain their numeric IDs;
 * M000 must not alias C000 (or the frame's zero/no-owner sentinel). */
enum { DOTR_EFFECT_B096 = (1u << 16) | 96u, DOTR_EFFECT_M000 = 2u << 16 };

/* Native renderers must select the matching typed fixed-member packages
 * and hold their sampled assets.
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

#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
/* Mode 1 admits one drawable C604/C605 slot, up to two C513 slots
 * with DOTR_DREAMCAST_PRACTICE_C513, or one C500 or C557 slot with
 * their respective profile flags. Cohorts never mix. Link and package
 * the selected profile with the matching typed draw gates. */
int dotr_practice_effects_draw(const dotr_campaign_effect_capture_t *capture);
#endif

#endif
