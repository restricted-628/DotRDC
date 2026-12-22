#ifndef DOTR_CAMPAIGN_STONE_SCENE_H
#define DOTR_CAMPAIGN_STONE_SCENE_H

#include "campaign_opening.h"

struct dotr_campaign_stone_scene_state;
typedef struct {
    struct dotr_campaign_stone_scene_state *state;
    uint32_t last_lease;
} dotr_campaign_stone_scene_t;

typedef struct {
    const dotr_practice_model_draw_t *const *models;
    uint32_t lease;
} dotr_campaign_stone_scene_view_t;

/* A scene-thread operation. The caller supplies an exclusive PAL8 bank and
 * aligned texture scratch until poll returns ready or close retires it. */
int dotr_campaign_stone_scene_begin(dotr_campaign_stone_scene_t *owner, uint32_t medium,
    unsigned palette, void *scratch, size_t capacity, dotr_model_verify_t verify);
int dotr_campaign_stone_scene_poll(dotr_campaign_stone_scene_t *owner, uint32_t medium);

/* Take a loan for publication or capture. Hold frame loans through their
 * last COMPLETE and until the replayable display bank is released. */
int dotr_campaign_stone_scene_acquire(dotr_campaign_stone_scene_t *owner,
    uint32_t medium, dotr_campaign_stone_scene_view_t *out);
int dotr_campaign_stone_scene_activate(const dotr_campaign_stone_scene_t *owner,
    uint32_t lease, bool retained);
int dotr_campaign_stone_scene_release(dotr_campaign_stone_scene_t *owner, uint32_t lease);

/* Stop admission and retry -EAGAIN until transport and scene loans retire.
 * Run before PVR shutdown. Any other failure preserves outstanding storage. */
int dotr_campaign_stone_scene_close(dotr_campaign_stone_scene_t *owner);

#endif
