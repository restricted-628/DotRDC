#ifndef DOTR_CAMPAIGN_MAP_WORLD_H
#define DOTR_CAMPAIGN_MAP_WORLD_H
#include "battle_fields.h"
#include "practice_actor_frame.h"
#include "practice_selection_tint.h"
#include "dreamcast/campaign_map_mode.h"
#include "dreamcast/campaign_draw.h"
#include "dreamcast/campaign_map_ui.h"

typedef struct {
    pvr_txr_surface_t target;
    pvr_render_ticket_t ticket;
    size_t prefix[4]; /* opaque, punch-through, ordered, sorted */
    unsigned x, y, width, height;
    bool submitted, uncertain;
} dotr_campaign_crop_t;

typedef struct {
    dotr_scene_model_frame_t scene;
    dotr_field_packet_buffer_t sorted, effects;
    dotr_practice_actor_frame_t leader;
    union {
        dotr_practice_tint_t fade;
        dotr_campaign_crop_t crop;
    };
    uint32_t lease;
    dotr_campaign_cloud_t cloud;
    int failure;
    bool stones, has_cloud, complete;
} dotr_campaign_map_frame_t;

/* Arm only a known map entry, before TkCamp_Init books the player's
 * leader. The presenter owns the PAL8 bank through a successful close. */
int dotr_campaign_map_arm(unsigned bank, uint32_t medium, dotr_model_verify_t verify);
int dotr_campaign_map_close(void);
/* Borrow with the map frame lease. Never retain past scene close. */
const pvr_poly_hdr_t *dotr_campaign_map_vmu_header(void);

/* Start with a zeroed bank. Supply empty scene/sorted spans, disjoint
 * coverage and dedicated color scratch. The UI sink uses its own ordered
 * span, not the map or crop prefixes. Capture once after mode readiness;
 * retry only finish while the offscreen render is pending. */
int dotr_campaign_map_capture(dotr_campaign_map_frame_t *frame, uint32_t medium,
    dotr_practice_model_work_t *work, const dotr_field_packet_buffer_t coverage[2],
    void *color, size_t capacity, const dotr_campaign_map_ui_t *ui);
int dotr_campaign_map_finish(dotr_campaign_map_frame_t *frame, const pvr_render_ticket_t *previous);
int dotr_campaign_map_activate(const dotr_campaign_map_frame_t *frame);
/* Also retire a failed capture. Wait for all replays and the last sampling
 * ticket before releasing a presented frame. */
int dotr_campaign_map_retire(dotr_campaign_map_frame_t *frame);
#endif
