#ifndef DOTR_CAMPAIGN_MAP_SCRIPT_H
#define DOTR_CAMPAIGN_MAP_SCRIPT_H
#include "dreamcast/campaign_map_ui.h"
#include "dreamcast/campaign_dialogue.h"

/* One call on the authored frame. Image numbers are TEXEVE ordinals,
 * not ephemeral texture slots. Text is measured before its clock ticks. */
typedef struct {
    dotr_campaign_ui_sink_t ui;
    int (*measure)(void *, int, unsigned *, unsigned *);
    int (*page)(void *, const dotr_campaign_dialogue_frame_t *);
    int (*name)(void *, unsigned, int, int);
} dotr_map_script_t;
int dotr_map_script_pictures(const dotr_map_script_t *, int event);
int dotr_map_script_dialogue(const dotr_map_script_t *);
#endif
