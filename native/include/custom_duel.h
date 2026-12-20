#pragma once
#include "resident.h"

enum {CUSTOM_MASTER_K,CUSTOM_MASTER_S,CUSTOM_MASTER_T,CUSTOM_MASTER_I,CUSTOM_MASTER_COUNT};
enum {CUSTOM_OPPONENT,CUSTOM_DECK,CUSTOM_FIELD,CUSTOM_LIFE,CUSTOM_CHARGE,CUSTOM_ABILITIES,CUSTOM_SAVE,CUSTOM_ROWS};
typedef struct {
    unsigned master, row, field, life, charge;
    bool abilities, editing;
    const char *notice;
} custom_duel_t;

const custom_duel_t *custom_duel_state(void);
const char *custom_duel_master_name(unsigned master);
void custom_duel_open(void);
void custom_duel_act(unsigned pressed,unsigned repeat);
