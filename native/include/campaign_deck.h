#pragma once
#include "resident.h"

enum {CAMPAIGN_DECK_ROWS=5,CAMPAIGN_DECK_SLOTS=3,CAMPAIGN_DECK_CARDS=40};
typedef struct {
    u16 trunk[854];
    u8 deck_entries[CAMPAIGN_DECK_CARDS];
    unsigned slot, column, cursor[2], count[2];
    unsigned view_card,view_angle;
    u16 reincarnated[3];
    bool reincarnate_confirm,reincarnate_result;
    const char *notice;
} campaign_deck_t;

const campaign_deck_t *campaign_deck_state(void);
void campaign_deck_open(void);
/* True when the player can close the screen. */
bool campaign_deck_act(unsigned pressed,unsigned repeat);
/* Readiness is checked against the saved profile before it becomes live. */
bool campaign_deck_ready(const void *profile,unsigned slot);
unsigned campaign_deck_active(const void *profile);
int campaign_deck_leader(void);
unsigned campaign_deck_reincarnation_count(void);
void campaign_deck_set_reincarnation_count(unsigned count);
void campaign_deck_record_duel(void);
