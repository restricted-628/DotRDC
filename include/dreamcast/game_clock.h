#ifndef DOTR_GAME_CLOCK_H
#define DOTR_GAME_CLOCK_H
#include <stdint.h>

/* NTSC-U gameplay deadlines expressed against the KOS monotonic clock.
 * The retail comparisons were strictly greater than N timing units. One
 * unit is 572/9 us: the first passing sample is ceil((N+1)*572/9). */
void dotr_game_clock_start(void);
void dotr_game_present_queued(void);
uint32_t dotr_game_refresh_count(void);
void dotr_mode_fade_sync(uint32_t refresh);
void dotr_game_wait_before_present(unsigned periods);
uint64_t dotr_game_elapsed_us(void);
#define DOTR_NTSC_DEADLINE_US(units) ((((units)+1)*572+8)/9)
enum {
    DOTR_GAME_PERIOD_US = DOTR_NTSC_DEADLINE_US(520),
    DOTR_GAME_SLOW_US = DOTR_NTSC_DEADLINE_US(540),
    DOTR_AI_BUDGET_US = DOTR_NTSC_DEADLINE_US(12000)
};
static inline int dotr_game_wait_expired(unsigned periods) {
    uint64_t limit = periods == 1 ? DOTR_GAME_PERIOD_US : DOTR_NTSC_DEADLINE_US((uint64_t)520*periods);
    return dotr_game_elapsed_us() >= limit;
}
static inline int dotr_game_frame_ticks(void) {
    return dotr_game_elapsed_us() >= DOTR_GAME_SLOW_US ? 2 : 1;
}
static inline int dotr_ai_time_expired(void) {
    return dotr_game_elapsed_us() >= DOTR_AI_BUDGET_US;
}
#undef DOTR_NTSC_DEADLINE_US
#endif
