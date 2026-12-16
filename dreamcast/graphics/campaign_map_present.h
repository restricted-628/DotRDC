#ifndef DOTR_CAMPAIGN_MAP_PRESENT_H
#define DOTR_CAMPAIGN_MAP_PRESENT_H

#include "campaign_map_hud.h"
#include "practice_world_frame.h"

enum { DOTR_MAP_BANKS = 3 };

/* Each layer receives its replay bank and the exact point in the ordered
 * stream. Capture synchronously, reserving gaps for late bindings. Only
 * finish may retry, and must never run a game clock. Keep texture leases
 * until retire, including failed or cancelled partial captures. */
typedef struct {
    unsigned index;
    dotr_map_panel_t *panel;
    dotr_field_packet_buffer_t *ordered;
} dotr_map_layer_sink_t;

typedef struct {
    int (*event)(const dotr_map_layer_sink_t *, int);
    /* Text and speaker chrome only. The presenter owns bars and Continue. */
    int (*dialogue)(const dotr_map_layer_sink_t *);
    int (*opponent)(const dotr_map_layer_sink_t *, const dotr_map_opponent_t *);
    int (*finish)(const dotr_map_layer_sink_t *, const pvr_render_ticket_t *);
    int (*activate)(unsigned);
    int (*retire)(unsigned);
    int (*close)(void);
} dotr_map_layers_t;

typedef struct {
    uint32_t (*medium)(void);
    dotr_model_verify_t verify;
    dotr_practice_model_work_t *work;
    dotr_practice_frame_buffers_t scratch;
    dotr_map_layers_t layers;
} dotr_map_presenter_t;

/* Call at black before TkCamp_Init. On -EAGAIN retry the same transition.
 * Keep the workspace live through display close/switch. The ordered layers
 * may use PAL4 37..40; effects use 41..47, field and HUD own the rest. */
int dotr_map_present_enter(const dotr_map_presenter_t *presenter);
int dotr_map_present_drain(uint32_t medium);
#endif
