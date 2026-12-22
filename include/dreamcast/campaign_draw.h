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

/* Visit the map's ground, castles, route markers and ship in draw order.
 * Copy optional XYZ overrides during the call. The visitor returns zero or
 * a fatal error; do not replay a tick to retry a partially captured scene.
 * The leader is still published through game slot 30 after the last visit. */
typedef int (*dotr_campaign_map_draw_t)(void *context, unsigned slot,
                                        const float position[3], const int rotation[3]);
int dotr_campaign_capture_map(dotr_campaign_map_draw_t draw, void *context);
bool dotr_campaign_map_cloud(dotr_campaign_cloud_t *cloud);

/* The first event holds the opaque cloud curtain during narration. */
bool dotr_campaign_opening_cloud_holds(void);
bool dotr_campaign_stone_revealing(void);

/* Capture the base layer of the two opening events after the game view
 * is applied. Call once per authored draw. A renderer must hold the
 * returned cloud state and its own model leases across replay. */
int dotr_campaign_capture_opening(dotr_campaign_stone_draw_t draw, void *context,
                                 dotr_campaign_cloud_t *cloud);

#endif
