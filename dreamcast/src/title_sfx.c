#include "dotr/title_sfx.h"

#include <dc/sound/sfxmgr.h>

#include <stdio.h>

static sfxhnd_t start_sfx = SFXHND_INVALID;
static sfxhnd_t move_sfx = SFXHND_INVALID;
static sfxhnd_t confirm_sfx = SFXHND_INVALID;

static void play(sfxhnd_t effect) {
    if(effect != SFXHND_INVALID) {
        snd_sfx_play(effect, 240, 128);
    }
}

bool title_sfx_init(
    const char *start_path,
    const char *move_path,
    const char *confirm_path
) {
    title_sfx_shutdown();
    start_sfx = snd_sfx_load(start_path);
    move_sfx = snd_sfx_load(move_path);
    confirm_sfx = snd_sfx_load(confirm_path);
    if(start_sfx == SFXHND_INVALID
        || move_sfx == SFXHND_INVALID
        || confirm_sfx == SFXHND_INVALID) {
        printf("One or more title sound effects could not be loaded.\n");
        return false;
    }
    return true;
}

void title_sfx_play_start(void) {
    play(start_sfx);
}

void title_sfx_play_move(void) {
    play(move_sfx);
}

void title_sfx_play_confirm(void) {
    play(confirm_sfx);
}

void title_sfx_shutdown(void) {
    if(start_sfx != SFXHND_INVALID) {
        snd_sfx_unload(start_sfx);
        start_sfx = SFXHND_INVALID;
    }
    if(move_sfx != SFXHND_INVALID) {
        snd_sfx_unload(move_sfx);
        move_sfx = SFXHND_INVALID;
    }
    if(confirm_sfx != SFXHND_INVALID) {
        snd_sfx_unload(confirm_sfx);
        confirm_sfx = SFXHND_INVALID;
    }
}
