#ifndef DOTR_TITLE_SFX_H
#define DOTR_TITLE_SFX_H

#include <stdbool.h>

bool title_sfx_init(
    const char *start_path,
    const char *move_path,
    const char *confirm_path
);
void title_sfx_play_start(void);
void title_sfx_play_move(void);
void title_sfx_play_confirm(void);
void title_sfx_shutdown(void);

#endif
