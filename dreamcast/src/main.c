#include <kos.h>

#include "dotr/app_state.h"
#include "dotr/opening_player.h"
#include "dotr/title_audio.h"
#include "dotr/title_sfx.h"
#include "dotr/title_video.h"

KOS_INIT_FLAGS(INIT_DEFAULT);

#define OPENING_PATH "/cd/MOVIE/OPMV_US.PSS"
#define TITLE_BACKGROUND_PATH "/cd/ASSETS/TITLE.RGB"
#define MENU_RGB_PATH "/cd/ASSETS/MENU.RGB"
#define MENU_ALPHA_PATH "/cd/ASSETS/MENU.A8"
#define TITLE_BGM_PATH "/cd/SOUND/BGM/00/0002.PCM"
#define START_SFX_PATH "/cd/SOUND/SYSTEM/START.WAV"
#define MOVE_SFX_PATH "/cd/SOUND/SYSTEM/MOVE.WAV"
#define CONFIRM_SFX_PATH "/cd/SOUND/SYSTEM/CONFIRM.WAV"

static uint32_t previous_buttons;

static dotr_input_t poll_input(void) {
    dotr_input_t input = {0};
    maple_device_t *controller = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    uint32_t buttons = 0;
    uint32_t pressed;

    if(controller) {
        cont_state_t *state = maple_dev_status(controller);
        if(state) {
            buttons = state->buttons;
        }
    }

    pressed = buttons & ~previous_buttons;
    previous_buttons = buttons;

    input.start = (pressed & CONT_START) != 0;
    input.confirm = (pressed & CONT_A) != 0;
    input.back = (pressed & CONT_B) != 0;
    input.up = (pressed & CONT_DPAD_UP) != 0;
    input.down = (pressed & CONT_DPAD_DOWN) != 0;
    return input;
}

int main(int argc, char **argv) {
    dotr_app_t app;
    bool title_audio_attempted = false;
    bool title_sfx_attempted = false;
    (void)argc;
    (void)argv;

    dotr_app_init(&app, true);
    if(!title_video_init(TITLE_BACKGROUND_PATH, MENU_RGB_PATH, MENU_ALPHA_PATH)) {
        printf("Unable to initialize title video.\n");
        return 1;
    }

    opening_player_init(OPENING_PATH);

    for(;;) {
        dotr_input_t input = poll_input();

        if(app.phase == DOTR_PHASE_OPENING && opening_player_tick()) {
            opening_player_shutdown();
            dotr_app_finish_opening(&app);
        }

        if(app.phase != DOTR_PHASE_OPENING && !title_audio_attempted) {
            title_audio_attempted = true;
            title_audio_start(TITLE_BGM_PATH);
        }

        if(app.phase != DOTR_PHASE_OPENING && !title_sfx_attempted) {
            title_sfx_attempted = true;
            title_sfx_init(START_SFX_PATH, MOVE_SFX_PATH, CONFIRM_SFX_PATH);
        }

        if(app.phase == DOTR_PHASE_TITLE_PROMPT && (input.start || input.confirm)) {
            title_sfx_play_start();
        }
        else if(app.phase == DOTR_PHASE_TITLE_MENU && (input.up || input.down)) {
            title_sfx_play_move();
        }
        else if(app.phase == DOTR_PHASE_TITLE_MENU && (input.confirm || input.start)) {
            title_sfx_play_confirm();
        }

        dotr_app_update(&app, &input);
        title_audio_poll();
        title_video_render(&app, timer_ms_gettime64());
        vid_flip(-1);
    }

    title_audio_stop();
    title_sfx_shutdown();
    title_video_shutdown();
    return 0;
}
