#ifndef DOTR_CAMPAIGN_MAP_H
#define DOTR_CAMPAIGN_MAP_H
#include "resident.h"
#include "campaign_flow.h"
#include "campaign_save.h"
typedef enum {MAP_DECK,MAP_SAVE,MAP_OPTIONS,MAP_HELP,MAP_NO_ICON} campaign_map_icon_t;
typedef struct {
    bool active,campaign,window_presented;
    bool encounter_presented,duel_unavailable,result_won,result_started,result_presented;
    bool hud_open,panel_closing,save_presented;
    campaign_map_icon_t hud_pick,hover_icon,panel;
    unsigned hud_step,panel_step,panel_pick,option_bits;
    campaign_save_status_t save_status;
    unsigned wins,losses,result_rose_ticks;
    bool final_save_prompt,final_save_accepted,movie_done,story_started;
    unsigned story_ticks,story_cue;
    unsigned faction,focus,zoom,cover,frame,cinema[3],destination_rise,window;
    unsigned place_rise[22];
    int hover_place;
    float x,z,hand_x,hand_y;
    campaign_flow_t flow;
} campaign_map_t;
void campaign_map_init(unsigned faction);
void campaign_map_restore(unsigned faction,unsigned focus,unsigned zoom);
void campaign_map_reset(void);
void campaign_map_act(unsigned pressed,unsigned held);
const campaign_map_t *campaign_map_state(void);
bool campaign_map_owns_cancel(void);
void campaign_map_launch_encounter(void);
void campaign_map_duel_return(bool won);
void campaign_map_movie_done(void);
void campaign_map_restore_progress(unsigned defeated,unsigned leader_place);
void campaign_map_restore_record(unsigned wins,unsigned losses);
void campaign_map_camera_axes(unsigned zoom,float *eye_y,float *fy,float *fz);
bool campaign_map_place_screen(unsigned place,float *x,float *y,float *radius);
void campaign_map_cursor_position(float *x,float *y);
uint64_t campaign_map_frame_token(void);
/* Called after successful PVR scene submission, not a GPU-retirement claim.
 * Tokens reject an old scene/frame; animation endpoints must be drawn before
 * their completion can advance the next executable stage. */
void campaign_map_frame_submitted(uint64_t token);
int campaign_map_selftest(void);
#endif
