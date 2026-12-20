#ifndef DOTR_APP_STATE_H
#define DOTR_APP_STATE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum dotr_phase {
    DOTR_PHASE_OPENING = 0,
    DOTR_PHASE_TITLE_PROMPT,
    DOTR_PHASE_TITLE_MENU,
    DOTR_PHASE_FEATURE_STUB
} dotr_phase_t;

typedef enum dotr_menu_item {
    DOTR_MENU_NEW_GAME = 0,
    DOTR_MENU_LOAD_GAME,
    DOTR_MENU_CUSTOM_DUEL,
    DOTR_MENU_TRADE,
    DOTR_MENU_ITEM_COUNT
} dotr_menu_item_t;

typedef struct dotr_input {
    bool start;
    bool confirm;
    bool back;
    bool up;
    bool down;
} dotr_input_t;

typedef struct dotr_app {
    dotr_phase_t phase;
    dotr_menu_item_t selected_item;
    dotr_menu_item_t chosen_item;
} dotr_app_t;

void dotr_app_init(dotr_app_t *app, bool play_opening);
void dotr_app_finish_opening(dotr_app_t *app);
void dotr_app_update(dotr_app_t *app, const dotr_input_t *input);
const char *dotr_menu_item_name(dotr_menu_item_t item);

#endif
