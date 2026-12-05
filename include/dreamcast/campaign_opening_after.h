#ifndef DOTR_CAMPAIGN_OPENING_AFTER_H
#define DOTR_CAMPAIGN_OPENING_AFTER_H

#include "dreamcast/campaign_choice.h"
#include "dreamcast/campaign_cinema.h"
#include "dreamcast/campaign_dialogue.h"
#include "dreamcast/campaign_name.h"
#include "dreamcast/campaign_narration.h"
#include "dreamcast/campaign_speaker.h"
#include "dreamcast/campaign_starter_stats.h"
#include "dreamcast/duel_window_icon.h"

typedef struct {
    dotr_campaign_name_frame_t name;
    dotr_campaign_choice_frame_t choice;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    dotr_campaign_starter_stats_t starter_stats;
    int16_t portrait_zoom;
    uint8_t left_portrait_alpha;
    bool draw_portraits;
#endif
    dotr_campaign_cinema_bar_t bars[2];
    dotr_campaign_narration_frame_t narration;
    dotr_campaign_dialogue_frame_t dialogue;
    dotr_campaign_speaker_window_t speakers[2];
    dotr_duel_window_icon_t continue_icon;
    bool active, draw_faces;
} dotr_campaign_opening_after_t;

/* Snapshot the mode-11 window phases and execute the source's draw-time
 * clocks once. ShFace capture follows this call at its original site. */
int dotr_game_opening_after(dotr_campaign_opening_after_t *out);

/* Campaign-local window gate and pre-cinema portion of Taku_Camp_2D. */
int dotr_campaign_opening_windows(dotr_campaign_opening_after_t *out);
void dotr_campaign_opening_windows_finish(void);

#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
bool dotr_campaign_departure_panels_event(void);
void dotr_campaign_departure_panels_capture(dotr_campaign_opening_after_t *out);
#endif

#endif
