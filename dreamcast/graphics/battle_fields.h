#ifndef DOTR_BATTLE_FIELDS_H
#define DOTR_BATTLE_FIELDS_H
#include "scene_models.h"

/* CPU recording spans for the map, not additional TA memory. Full-visibility
 * map placements reach 848864 opaque and 231808 ordered bytes independently. */
enum {
    DOTR_MAP_OPAQUE_BYTES = 832 * 1024,
    DOTR_MAP_ORDERED_BYTES = 240 * 1024,
    DOTR_MAP_CUTOUT_BYTES = 32 * 1024
};

typedef struct {
    struct dotr_battle_fields_state *state;
    uint32_t serial;
} dotr_battle_fields_t;

/* One mask per field, shared by all frames holding its lease. */
typedef struct {
    pvr_txr_surface_t surface;
    uint16_t anchors[2][2], actor_id[2];
} dotr_battle_contacts_t;
dotr_battle_contacts_t *dotr_battle_contacts(dotr_battle_fields_t *owner, uint32_t lease);

typedef struct {
    const dotr_practice_model_draw_t *slots[13]; /* 7..19; empty slots NULL */
    uint16_t numbers[13]; /* Authored IDs, not always in slot order; 999 absent. */
    unsigned stage;
    uint32_t lease;
} dotr_battle_field_view_t;

/* Zero initialize. Caller reserves the selected contiguous PAL8 banks until
 * close, and activates them outside any incompatible render or replay. */
int dotr_battle_field_palettes(unsigned stage);
int dotr_battle_fields_begin(dotr_battle_fields_t *owner, unsigned stage, unsigned first_bank,
                             unsigned banks, uint32_t medium, dotr_model_verify_t verify);
int dotr_battle_fields_poll(dotr_battle_fields_t *owner, uint32_t medium);
/* With the campaign catalogue, begin reserves group 3/2. Use the common
 * poll, publish, activate, release and close calls. The campaign world
 * captures the leader after the map has updated its game transform. */
int dotr_map_fields_begin(dotr_battle_fields_t *owner, unsigned bank, uint32_t medium,
                          dotr_model_verify_t verify);
int dotr_campaign_fields_begin(dotr_battle_fields_t *owner, unsigned set, unsigned bank,
                               uint32_t medium, dotr_model_verify_t verify);
int dotr_map_fields_acquire(dotr_battle_fields_t *owner, uint32_t medium, uint32_t *lease,
                            dotr_scene_models_t *scene);
/* Once ready, publish on the game thread before SzBattle_Init. A successful
 * close retires the publication only after all frame leases are released. */
int dotr_battle_fields_publish(dotr_battle_fields_t *owner, uint32_t medium);
int dotr_battle_fields_acquire(dotr_battle_fields_t *owner, uint32_t medium,
                               dotr_battle_field_view_t *view);
int dotr_battle_fields_activate(const dotr_battle_fields_t *owner, uint32_t lease);
/* Borrow the validated slot set for immediate capture only. The lease must
 * cover capture, replay and the last render using the resulting packets. */
int dotr_battle_fields_scene(const dotr_battle_fields_t *owner, uint32_t lease,
                            dotr_scene_models_t *scene);
/* Capture once after the game has published the matching slots and view. */
int dotr_battle_fields_capture(const dotr_battle_fields_t *owner, uint32_t lease,
    dotr_scene_model_frame_t *frame, dotr_practice_model_work_t *work,
    dotr_scene_special_t special, void *context);
int dotr_battle_fields_release(dotr_battle_fields_t *owner, uint32_t lease);
/* Retry after observed reader retirement / last sampling ticket COMPLETE. */
int dotr_battle_fields_close(dotr_battle_fields_t *owner);
#endif
