#include "dotr/app_state.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void update(dotr_app_t *app, dotr_input_t input) {
    dotr_app_update(app, &input);
}

int main(void) {
    dotr_app_t app;

    dotr_app_init(&app, true);
    assert(app.phase == DOTR_PHASE_OPENING);
    update(&app, (dotr_input_t){ .start = true });
    assert(app.phase == DOTR_PHASE_OPENING);

    dotr_app_finish_opening(&app);
    assert(app.phase == DOTR_PHASE_TITLE_PROMPT);
    update(&app, (dotr_input_t){ .start = true });
    assert(app.phase == DOTR_PHASE_TITLE_MENU);
    assert(app.selected_item == DOTR_MENU_NEW_GAME);

    update(&app, (dotr_input_t){ .up = true });
    assert(app.selected_item == DOTR_MENU_TRADE);
    update(&app, (dotr_input_t){ .down = true });
    assert(app.selected_item == DOTR_MENU_NEW_GAME);
    update(&app, (dotr_input_t){ .down = true });
    assert(app.selected_item == DOTR_MENU_LOAD_GAME);
    assert(strcmp(dotr_menu_item_name(app.selected_item), "CONTINUE") == 0);

    update(&app, (dotr_input_t){ .confirm = true });
    assert(app.phase == DOTR_PHASE_FEATURE_STUB);
    assert(app.chosen_item == DOTR_MENU_LOAD_GAME);
    update(&app, (dotr_input_t){ .back = true });
    assert(app.phase == DOTR_PHASE_TITLE_MENU);
    update(&app, (dotr_input_t){ .back = true });
    assert(app.phase == DOTR_PHASE_TITLE_PROMPT);

    puts("title state tests passed");
    return 0;
}
