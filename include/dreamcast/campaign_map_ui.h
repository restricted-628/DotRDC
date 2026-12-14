#ifndef DOTR_CAMPAIGN_MAP_UI_H
#define DOTR_CAMPAIGN_MAP_UI_H
#include "dreamcast/campaign_window.h"
#include "dreamcast/campaign_cinema.h"
#include "dreamcast/maple_controls.h"
#include "dreamcast/model_view.h"

typedef enum {
    DOTR_MAP_LABEL, DOTR_MAP_DIGITS, DOTR_MAP_MESSAGE
} dotr_map_text_kind_t;

typedef struct {
    dotr_map_text_kind_t kind;
    int x, y, font, flags, count, value;
    float scale_x, scale_y;
    uint8_t color[4];
    uint8_t label[6];
} dotr_map_text_t;

typedef struct {
    int x, y, width, height, distance, alpha, leader;
    /* Crop in the original 640x448 viewport, before display letterboxing.
     * The model callback runs on the pushed camera, before slot 31 ticks. */
    int crop_left, crop_width;
    dotr_model_view_t view;
} dotr_map_opponent_t;

/* Synchronous capture, not a replay interface. Copy each item into the
 * frame before returning. All callbacks return zero or a negative error,
 * except width (positive pixel width from the prepared message index).
 * Bind button prompts to the Maple artwork by action, not PS2 sprite ID. */
typedef struct {
    dotr_campaign_ui_sink_t quads;
    int (*width)(void *, int message);
    int (*text)(void *, const dotr_map_text_t *);
    int (*button)(void *, unsigned maple_key, int x, int y);
    int (*event)(void *, int event);
    int (*dialogue)(void *, const dotr_campaign_cinema_bar_t bars[2]);
    int (*opponent)(void *, const dotr_map_opponent_t *);
    int (*reward)(void *, int side, int x, int rotation);
} dotr_campaign_map_ui_t;

/* Capture once after the player and before faces. On error discard the
 * frame; a retry must not repeat gameplay, roster or animation changes. */
int dotr_campaign_map_after(const dotr_campaign_map_ui_t *ui);
#endif
