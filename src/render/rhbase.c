/* Game presentation on the Dreamcast. */
#include "common.h"
#include "dreamcast/scanout.h"
#include "dreamcast/game_clock.h"
#include "dreamcast/native_scene.h"
#ifdef DOTR_DREAMCAST_CAMPAIGN_OPENING
#include "../../dreamcast/graphics/campaign_opening_world.h"
#endif

static unsigned draw_bank;
static void (*before_display)(void);

static void reset_presentation(void) {
    draw_bank = 0;
    before_display = NULL;
}

enum { TERM_FILES, TERM_CARD, TERM_DISPLAY, TERM_DISPLAY_ONLY, TERM_DONE };
static int term_phase=TERM_DONE, term_failure;


static int stop_screen_checked(void) {
    int status=dotr_display_close_status();
    if(status!=1) return status;
    reset_presentation();
    return 1;
}

int dotr_stop_screen(void) {
    return stop_screen_checked()==1;
}


/* Ends the renderer. */
s32 RhBase_Term(void) {
    if(term_failure) return term_failure;
    if(term_phase==TERM_DONE) return 1;
    if(term_phase==TERM_FILES) {
        int rc=RhFile_Term();
        if(rc<=0) { term_failure=rc; return rc; }
        term_phase=TERM_CARD;
    }
    if(term_phase==TERM_CARD) {
        int rc=RhMemCard_Term();
        if(rc<=0) { term_failure=rc; return rc; }
        term_phase=TERM_DISPLAY;
    }
    int status=stop_screen_checked();
    if(status!=1) { term_failure=status; return status; }
    if(term_phase!=TERM_DISPLAY_ONLY) {
        RhView_Term();
        RhGeom_Term();
    }
    term_phase=TERM_DONE;
    return 1;
}


unsigned dotr_native_game_bank(void) {
    return draw_bank;
}

int dotr_native_game_flip(void) {
    dotr_game_wait_before_present();
    if(before_display) before_display();
    if(dotr_native_flip(draw_bank) < 0)
        dotr_native_unsupported("flip or pending fade");
    draw_bank ^= 1u;
    int ticks = dotr_game_frame_ticks();
    dotr_game_clock_start();
    return ticks;
}

/* Called on the game thread, after pacing and before the bank changes. */
s32 RhBase_SetVSyncCallback(void (*callback)(void)) {
    before_display = callback;
    return 1;
}

/* Logical camera space. Scene math consumes biased XY and a 24-bit
 * depth interval. PVR vertices use screen pixels and reciprocal depth. */
f32 RhBase_GetAspectY(s32 *out) {
    if(out) *out = 2;
    return 1.0f;
}

s32 RhBase_GetScreenSize(s32 *outW, s32 *outH) {
    *outW = DOTR_GAME_WIDTH;
    *outH = DOTR_GAME_HEIGHT;
    return 1;
}

s32 RhBase_GetScreenCenter(s32 *outX, s32 *outY) {
    *outX = *outY = 2048;
    return 1;
}

s32 RhBase_GetZMinMax(s32 *outMin, s32 *outMax) {
    *outMin = 0;
    *outMax = 0xffffff;
    return 1;
}

int dotr_copy_shown_frame(u16 *dst) {
    return dst && dotr_native_display_active() && dotr_native_copy_shown_frame(dst);
}

int dotr_native_game_open(void) {
    extern void dotr_boot_disc_failure(void);
    if(dotr_native_display_active()) return 0;
    if(!RhFile_Init()) {
        dotr_boot_disc_failure();
        return 0;
    }
#ifdef DOTR_DREAMCAST_CAMPAIGN_OPENING
    if(dotr_campaign_opening_world_install()<0) {
        RhFile_Term();
        return 0;
    }
#endif
    if(dotr_native_display_open()<0) {
        if(dotr_native_display_active()) { term_phase=TERM_DISPLAY_ONLY; term_failure=0; }
        RhFile_Term();
        return 0;
    }
    term_phase=TERM_FILES;
    term_failure=0;
    reset_presentation();
    dotr_game_clock_start();
    RhGeom_Init();
    RhView_Init();
    if(!RhMemCard_Init()) {
        RhView_Term(); RhGeom_Term();
        term_phase=dotr_stop_screen() ? TERM_DONE : TERM_DISPLAY_ONLY;
        RhFile_Term();
        return 0;
    }
    dotr_wait_vblank();
    return 1;
}
