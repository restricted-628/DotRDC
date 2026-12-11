/* Game deadlines use elapsed KOS time. Only the legacy counter API converts
 * it to logical scanlines; physical VGA scan rate does not change game time. */
#include <arch/timer.h>
#include <dc/video.h>
#include "dreamcast/scanout.h"
#include "dreamcast/game_clock.h"

static uint64_t frame_start;
static int pal;

void dotr_wait_vblank(void) {
    vid_waitvbl();
}

void dotr_game_clock_start(void) {
    pal = 0;
    frame_start = timer_us_gettime64();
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
