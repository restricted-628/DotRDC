#ifndef DOTR_TITLE_H
#define DOTR_TITLE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t intensity, selected, menu_alpha, prompt_shade;
    bool prompt_only;
} dotr_title_state_t;

/* One means an authored title layer, zero means the mode transition suppresses
 * drawing, and a negative result rejects a different mode/debug surface. */
int dotr_game_title_snapshot(dotr_title_state_t *out);
/* 1: rose data pending, retry the same snapshot; 0: recorded; <0: error. */
int dotr_native_title_record(const dotr_title_state_t *state);
int dotr_native_title_release_legacy(void);

#endif
