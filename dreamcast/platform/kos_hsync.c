/* Model the game's 16-bit, HBlank-clocked Timer 1 from KOS monotonic time.
 * Use the logical video standard, not the monitor's physical VGA scan rate. */
#include <arch/timer.h>
#include <dc/video.h>
#include "dreamcast/scanout.h"

static uint64_t frame_start;
static int pal;

void dotr_wait_vblank(void) {
    vid_waitvbl();
}

void dotr_hsync_reset(int crt_mode) {
    pal = crt_mode == 3;
    frame_start = timer_us_gettime64();
}

int dotr_hsync_count(void) {
    uint64_t us = timer_us_gettime64() - frame_start;
    /* 525 lines per two NTSC fields at 60000/1001 fields/s; PAL 625 at 50. */
    return (uint16_t)(pal ? us / 64 : us * 63 / 4004);
}
