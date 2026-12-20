#include "dotr/app_state.h"

static const char *const MENU_NAMES[DOTR_MENU_ITEM_COUNT] = {
    "NEW GAME",
    "CONTINUE",
    "CUSTOM DUEL",
    "TRADE"
};

void dotr_app_init(dotr_app_t *app, bool play_opening) {
    app->phase = play_opening ? DOTR_PHASE_OPENING : DOTR_PHASE_TITLE_PROMPT;
    app->selected_item = DOTR_MENU_NEW_GAME;
    app->chosen_item = DOTR_MENU_NEW_GAME;
}

void dotr_app_finish_opening(dotr_app_t *app) {
    if(app->phase == DOTR_PHASE_OPENING) {
        app->phase = DOTR_PHASE_TITLE_PROMPT;
    }
}

void dotr_app_update(dotr_app_t *app, const dotr_input_t *input) {
    if(app->phase == DOTR_PHASE_OPENING) {
        return;
    }

    if(app->phase == DOTR_PHASE_TITLE_PROMPT) {
        if(input->start || input->confirm) {
            app->phase = DOTR_PHASE_TITLE_MENU;
        }
        return;
    }

    if(app->phase == DOTR_PHASE_TITLE_MENU) {
        if(input->up) {
            app->selected_item = app->selected_item == DOTR_MENU_NEW_GAME
                ? (dotr_menu_item_t)(DOTR_MENU_ITEM_COUNT - 1)
                : (dotr_menu_item_t)(app->selected_item - 1);
        }

        if(input->down) {
            app->selected_item = (dotr_menu_item_t)(
                (app->selected_item + 1) % DOTR_MENU_ITEM_COUNT
            );
        }

        if(input->back) {
            app->phase = DOTR_PHASE_TITLE_PROMPT;
        }
        else if(input->confirm || input->start) {
            app->chosen_item = app->selected_item;
            app->phase = DOTR_PHASE_FEATURE_STUB;
        }
        return;
    }

    if(app->phase == DOTR_PHASE_FEATURE_STUB && input->back) {
        app->phase = DOTR_PHASE_TITLE_MENU;
    }
}

const char *dotr_menu_item_name(dotr_menu_item_t item) {
    if(item < 0 || item >= DOTR_MENU_ITEM_COUNT) {
        return "UNKNOWN";
    }
    return MENU_NAMES[item];
}
