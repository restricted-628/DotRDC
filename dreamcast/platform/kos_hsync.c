/* Pace game updates with KOS time and PVR refreshes. */
#include <arch/timer.h>
#include <dc/pvr.h>
#include <kos/thread.h>
#include "dreamcast/game_clock.h"

static uint64_t frame_start;
static unsigned frame_vblank;
static unsigned queued;

uint32_t dotr_game_refresh_count(void) {
    return (uint32_t)pvr_get_vbl_count();
}

void dotr_game_clock_start(void) {
    queued = 0;
    frame_vblank = (unsigned)pvr_get_vbl_count();
    frame_start = timer_us_gettime64();
}

void dotr_game_present_queued(void) {
    queued = 1;
}

/* A normal DISPLAYED wait consumes the final refresh. A scene submitted
 * before capture can already be on screen, so count both refreshes then.
 * Count refreshes spent updating the game too. Never charge another
 * two fields to a late frame, or block forever on a stalled counter. */
void dotr_game_wait_before_present(void) {
    const unsigned prior_fields = 1u + queued;
    while((unsigned)pvr_get_vbl_count() - frame_vblank < prior_fields &&
          dotr_game_elapsed_us() < DOTR_GAME_PERIOD_US)
        thd_pass();
}

uint64_t dotr_game_elapsed_us(void) {
    return timer_us_gettime64() - frame_start;
}
