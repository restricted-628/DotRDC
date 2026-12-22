#ifndef DOTR_CAMPAIGN_MAP_HUD_H
#define DOTR_CAMPAIGN_MAP_HUD_H
#include "campaign_map_text.h"
#ifdef DOTR_SCENE_BANKS
#include "scene_bank.h"
#endif
#include "campaign_window_draw.h"
#include "duel_window_media.h"

/* HUD owns PAL8 0/1 and PAL4 32..36; leave PAL8 3 to the map field.
 * All three replay banks borrow the same immutable font and window assets. */
typedef struct {
    dotr_duel_window_media_t windows;
    dotr_vram_read_t read;
#ifdef DOTR_SCENE_BANKS
    dotr_scene_writer_t writer;
#endif
    pvr_txr_surface_t atlas;
    dotr_map_layout_t layout;
    dotr_map_font_t font;
    unsigned chunk;
    int fault;
    bool ready, closing, active;
} dotr_map_hud_t;

typedef struct {
    dotr_duel_panel_frame_t view;
    dotr_campaign_window_materials_t materials;
    dotr_map_quad_writer_t writer;
    dotr_map_hud_t *owner;
} dotr_map_panel_t;

int dotr_map_hud_poll(dotr_map_hud_t *, uint32_t medium, dotr_model_verify_t);
int dotr_map_hud_capture(dotr_map_hud_t *, uint32_t medium, dotr_map_panel_t *,
                         dotr_field_packet_buffer_t *, dotr_campaign_map_ui_t *);
int dotr_map_hud_activate(dotr_map_panel_t *, bool retained);
int dotr_map_hud_release(dotr_map_panel_t *);
int dotr_map_hud_close(dotr_map_hud_t *);
#endif
