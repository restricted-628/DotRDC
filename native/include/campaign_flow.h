#ifndef DOTR_CAMPAIGN_FLOW_H
#define DOTR_CAMPAIGN_FLOW_H
#include <stdbool.h>
#include <stdint.h>

#define CAMPAIGN_PATH_CAPACITY 64
#define CAMPAIGN_LANCASTER_ROUTES 14
enum {
    CAMPAIGN_LANCASTER_REGULAR = 0x77c,
    CAMPAIGN_BOSWORTH = 7, CAMPAIGN_STONEHENGE = 11,
    CAMPAIGN_SETO_WON = 1u << CAMPAIGN_STONEHENGE,
    CAMPAIGN_LANCASTER_CLEARED = 1u << 15,
    CAMPAIGN_LANCASTER_DUELS = CAMPAIGN_LANCASTER_REGULAR | (1u << CAMPAIGN_BOSWORTH) | CAMPAIGN_SETO_WON,
    CAMPAIGN_LANCASTER_PROGRESS = CAMPAIGN_LANCASTER_DUELS | CAMPAIGN_LANCASTER_CLEARED
};
enum {
    CAMPAIGN_YORK_FIRST = 12, CAMPAIGN_YORK_MAI = 14, CAMPAIGN_YORK_DOCK = 15,
    CAMPAIGN_YORK_MAKO = 16, CAMPAIGN_YORK_BOULOGNE = 17, CAMPAIGN_YORK_JOEY = 18,
    CAMPAIGN_YORK_BRITAIN_WON = 7, CAMPAIGN_YORK_DUELS = 31
};
enum {
    CAMPAIGN_OPPONENT_CHALLENGE_BASE = 10000,
    CAMPAIGN_YORK_BOARDING = 12040, CAMPAIGN_YORK_AT_SEA = 12041, CAMPAIGN_YORK_LANDING = 105,
    CAMPAIGN_RICHARD_CHALLENGE = 108, CAMPAIGN_SETO_CHALLENGE = 112, CAMPAIGN_MANAWYDDAN_CHALLENGE = 113,
    CAMPAIGN_YORK_LETTER = 11120, CAMPAIGN_YORK_LETTER_PICTURE = 11122, CAMPAIGN_BOSWORTH_REVEAL = 11124,
    CAMPAIGN_RICHARD_AFTERMATH = 11140, CAMPAIGN_STONEHENGE_REVEAL = 11149,
    CAMPAIGN_SETO_AFTERMATH = 11160, CAMPAIGN_MANAWYDDAN_ARRIVAL = 11162,
    CAMPAIGN_MANAWYDDAN_AFTERMATH = 11180, CAMPAIGN_EPILOGUE_PICTURE = 11182, CAMPAIGN_EPILOGUE = 11184
};
typedef struct { float x,z; } campaign_point_t;
/* count is the last valid point index, matching CampaignRoute.count. */
typedef struct { campaign_point_t point[CAMPAIGN_PATH_CAPACITY]; unsigned count; } campaign_path_t;
typedef struct { unsigned point,fraction; bool done; campaign_point_t position; } campaign_motion_t;
bool campaign_path_build(unsigned side,unsigned route,campaign_path_t *out);
bool campaign_route_endpoints(unsigned side,unsigned route,unsigned *from,unsigned *to);
void campaign_motion_begin(campaign_motion_t *motion,const campaign_path_t *path);
/* Motion consumes a successfully built path and its initialized motion only. */
void campaign_motion_tick(campaign_motion_t *motion,const campaign_path_t *path);

typedef enum {
    CAMPAIGN_FLOW_OFF, CAMPAIGN_FLOW_SHIP_PREPARE, CAMPAIGN_FLOW_SHIP_TRAVEL,
    CAMPAIGN_FLOW_ARRIVAL_REVEAL, CAMPAIGN_FLOW_ARRIVAL_TEXT,
    CAMPAIGN_FLOW_STORY_READY, CAMPAIGN_FLOW_BREST_PAN, CAMPAIGN_FLOW_BREST_WAIT, CAMPAIGN_FLOW_BREST_TALK,
    CAMPAIGN_FLOW_BREST_EXIT, CAMPAIGN_FLOW_ROUTE_REVEAL,
    CAMPAIGN_FLOW_ROUTE_READY, CAMPAIGN_FLOW_LEADER_TRAVEL,
    CAMPAIGN_FLOW_ENCOUNTER_READY, CAMPAIGN_FLOW_RESULT, CAMPAIGN_FLOW_EVENT,
    CAMPAIGN_FLOW_END_SAVE, CAMPAIGN_FLOW_END_MOVIE, CAMPAIGN_FLOW_COMPLETE
} campaign_flow_phase_t;
typedef struct { unsigned arena,stage,side,menu3_deck,menu4_deck,mode,param; } campaign_encounter_t;
const char *campaign_duelist_name(unsigned stage);
unsigned campaign_duelist_stage(unsigned side,unsigned arena,uint32_t defeated);
unsigned campaign_victory_bit(unsigned side,unsigned arena,unsigned stage);
typedef struct {
    campaign_path_t path;
    uint16_t rise[CAMPAIGN_PATH_CAPACITY];
    unsigned point,place;
} campaign_branch_t;
typedef struct {
    campaign_flow_phase_t phase;
    unsigned side,scene,route,from,to,leader_place,leader_alpha,focus_step,focus_phase;
    unsigned cinema_mode,cinema_request,cinema_completed;
    unsigned reveal_point,leader_step;
    uint16_t rise[CAMPAIGN_PATH_CAPACITY];
    /* Set only from completed presentation work for this flow instance. */
    bool destination_visible,arrival_text_complete,window_closed,story_complete;
    uint32_t reached,selectable,open_routes,reveal_places,defeated;
    unsigned picture_pan;
    campaign_point_t camera,camera_from,leader;
    campaign_path_t path;
    campaign_motion_t ship;
    campaign_branch_t branches[CAMPAIGN_LANCASTER_ROUTES];
} campaign_flow_t;
/* Explicit renderer acknowledgements: no fabricated cinema, place-reveal,
 * dialogue or duel completion. Requests are scoped to a live flow instance. */
bool campaign_flow_begin(campaign_flow_t *flow,unsigned side);
bool campaign_flow_cinema_done(campaign_flow_t *flow,unsigned request);
void campaign_flow_tick(campaign_flow_t *flow);
bool campaign_flow_confirm_brest(campaign_flow_t *flow);
bool campaign_flow_select(campaign_flow_t *flow,unsigned place);
bool campaign_flow_cancel_selection(campaign_flow_t *flow);
bool campaign_flow_encounter(const campaign_flow_t *flow,campaign_encounter_t *out);
void campaign_flow_restore_lancaster(campaign_flow_t *flow,uint32_t defeated);
void campaign_flow_lancaster_win(campaign_flow_t *flow);
unsigned campaign_york_destination(uint32_t defeated);
void campaign_flow_restore_york(campaign_flow_t *flow,uint32_t defeated,unsigned focus);
void campaign_flow_york_win(campaign_flow_t *flow);
void campaign_flow_event_begin(campaign_flow_t *flow,unsigned scene);
bool campaign_flow_event_advance(campaign_flow_t *flow);
bool campaign_lancaster_progress_valid(uint32_t defeated);
uint32_t campaign_lancaster_places(uint32_t defeated);
int campaign_flow_selftest(void);
#endif
