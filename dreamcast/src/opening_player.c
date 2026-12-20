#include "dotr/opening_player.h"

#include <stdio.h>

static bool finished;

bool opening_player_init(const char *path) {
    /*
     * This is the explicit handoff point for the PSS replacement currently
     * under development. Keeping it behind this interface prevents the movie
     * decoder from owning title/menu state or audio initialization.
     */
    printf("Opening player pending for %s; continuing to title.\n", path);
    finished = false;
    return true;
}

bool opening_player_tick(void) {
    if(!finished) {
        finished = true;
    }
    return finished;
}

void opening_player_shutdown(void) {
    finished = true;
}
