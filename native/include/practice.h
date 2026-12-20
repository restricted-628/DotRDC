#ifndef DOTR_PRACTICE_H
#define DOTR_PRACTICE_H
#include "resident.h"
#include "campaign_flow.h"
enum { PRACTICE_CAMPAIGN_LESSONS=3, PRACTICE_LESSONS=5 };
typedef enum { PRACTICE_INTRO, PRACTICE_HELP, PRACTICE_STANDALONE, CAMPAIGN_MATCH, CUSTOM_MATCH } practice_origin_t;
typedef struct {
    bool active,requested,returning,inspect,grave,advancing;
    bool scripted_grave;
    practice_origin_t origin;
    unsigned lesson;
    unsigned arena,stage,campaign_side;
    unsigned master,custom_life,custom_charge;
    bool custom_abilities;
    unsigned grave_side,grave_start[2],grave_cursor[2];
    unsigned inspect_page,inspect_hand_slot;
    bool inspect_from_hand;
    unsigned leader[2],deck[2][40],life[2],terrain[49];
    unsigned cursor_x,cursor_z,focus,zoom,frame;
} practice_state_t;
const practice_state_t *practice_state(void);
void practice_request(void);
bool practice_request_lesson(unsigned lesson);
bool practice_request_help(unsigned lesson);
bool campaign_duel_available(const campaign_encounter_t *encounter);
bool practice_request_campaign(const campaign_encounter_t *encounter);
bool practice_request_custom(unsigned master,unsigned field,unsigned life,unsigned charge,bool abilities);
void practice_reset(void);
bool practice_init(void);
void practice_shutdown(void);
void practice_mode_leave(void);
bool practice_advance(void);
void practice_act(unsigned pressed);
unsigned practice_grave_card(unsigned side,unsigned index);
bool practice_script_grave(unsigned keys);
void practice_elapsed(unsigned microseconds);
bool practice_resume_campaign(void);
int practice_selftest(void);
#endif
