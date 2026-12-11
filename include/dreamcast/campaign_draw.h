#ifndef DOTR_CAMPAIGN_DRAW_H
#define DOTR_CAMPAIGN_DRAW_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t rgba[4][4];
    uint32_t depth;
} dotr_campaign_cloud_t;

/* The rotation override is borrowed during the visit. Empty and disabled
 * slots are handled by the scene's admitted model provider. */
typedef int (*dotr_campaign_stone_draw_t)(void *context, unsigned slot, const int rotation[3]);

int dotr_campaign_capture_stone(dotr_campaign_stone_draw_t draw, void *context);

/* The first event holds the opaque cloud curtain during narration. */
bool dotr_campaign_opening_cloud_holds(void);

/* Capture the base layer of the two opening events after the game view
 * is applied. Call once per authored draw. A renderer must hold the
 * returned cloud state and its own model leases across replay. */
int dotr_campaign_capture_opening(dotr_campaign_stone_draw_t draw, void *context,
                                 dotr_campaign_cloud_t *cloud);

#endif
