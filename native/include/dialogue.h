#ifndef DOTR_DIALOGUE_H
#define DOTR_DIALOGUE_H
#include "resident.h"
typedef enum {DIALOGUE_WAIT, DIALOGUE_TALK, DIALOGUE_OPEN_NAME, DIALOGUE_NAME, DIALOGUE_CLOSE_NAME, DIALOGUE_PRACTICE, DIALOGUE_PRACTICE_PENDING, DIALOGUE_DECK, DIALOGUE_FACTION, DIALOGUE_DEPART, DIALOGUE_NEXT} dialogue_phase_t;
typedef struct {
    s16 talkStep,talkPage,talkMessageCount,talkSpeaker;
    s16 unk53A0,unk5380[4][4],duelistSlide[2],duelistState[2],eventPictureZoom;
    u8 unk53B4,unk53B5;
    dialogue_phase_t phase;
    unsigned window_open;bool window_closing;
    unsigned frame,bar,row,column,table,length,typing,picked_table,picked_cell;
    u16 name[12],deck_choices[3];
    unsigned deck_set,scene,message_base,choice,turn,turn_ticks,selected_deck,leader;
    s16 deck_slide[3];
    unsigned deck_phase,deck_done,deck_sound;
    bool deck_applied;
    unsigned faction,route_scene,route_entry,completed_factions;
    bool route_selected;
    unsigned picture_fade_state,picture_fade_ticks,departure_cover,map_scene;
} dialogue_state_t;
void dialogue_init(void);
void dialogue_practice_return(void);
void dialogue_begin_map_story(unsigned scene);
void dialogue_begin_map_event(unsigned scene);
unsigned dialogue_map_speaker(void);
void dialogue_begin_map_result(unsigned scene,unsigned side);
void dialogue_resume_map(unsigned faction,unsigned deck,unsigned completed_factions);
void dialogue_resume_allegiance(unsigned deck,unsigned completed_factions);
void dialogue_act(unsigned pressed,unsigned held);
const dialogue_state_t *dialogue_state(void);
u16 dialogue_name_code(unsigned table,unsigned cell);
unsigned dialogue_message_index(void);
bool dialogue_wants_cards(void);
bool dialogue_wants_kaiba(void);
int dialogue_selftest(void);
#endif
