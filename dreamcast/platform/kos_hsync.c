/* Game deadlines use elapsed KOS time. Only the legacy counter API converts
 * it to logical scanlines; physical VGA scan rate does not change game time. */
#include <arch/timer.h>
#include <dc/video.h>
#include <dc/pvr.h>
#include <kos/thread.h>
#include "dreamcast/scanout.h"
#include "dreamcast/game_clock.h"

static uint64_t frame_start;
static unsigned frame_vblank;
static int pal;

uint32_t dotr_game_refresh_count(void) {
    return (uint32_t)pvr_get_vbl_count();
}

void dotr_wait_vblank(void) {
    vid_waitvbl();
}

void dotr_game_clock_start(void) {
    pal = 0;
    frame_vblank = (unsigned)pvr_get_vbl_count();
    frame_start = timer_us_gettime64();
}

/* Native banks wait for DISPLAYED, which consumes the final refresh.
 * Count refreshes spent updating the game too. Never charge another
 * two fields to a late frame, or block forever on a stalled counter. */
void dotr_game_wait_before_present(unsigned periods) {
    if(!periods) return;
    const unsigned prior_fields = 2u * periods - 1u;
    while((unsigned)pvr_get_vbl_count() - frame_vblank < prior_fields &&
          !dotr_game_wait_expired(periods))
        thd_pass();
}

uint64_t dotr_game_elapsed_us(void) {
    return timer_us_gettime64() - frame_start;
}

/* Compatibility ABI for callers explicitly asking for a field counter. */
void dotr_hsync_reset(int crt_mode) {
    pal = crt_mode == 3;
    frame_start = timer_us_gettime64();
}

int dotr_hsync_count(void) {
    uint64_t us = dotr_game_elapsed_us();
    /* 525 lines per two NTSC fields at 60000/1001 fields/s; PAL 625 at 50. */
    return (uint16_t)(pal ? us / 64 : us * 63 / 4004);
}
