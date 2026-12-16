/* Exercise the selected game's frame wait with controlled device endpoints. */
#include <stddef.h>
#include <stdint.h>

struct screen {
    uint8_t prefix[0x294];
    void (*before_display)(void), (*before_wait)(void);
    uint8_t tail[4];
} screenState;
_Static_assert(sizeof(screenState) == 0x2a0, "SH-4 screen state fixture");
int frameSkipCounter;
static unsigned trace[16], count, hsync;
volatile unsigned checks, failures;
static void note(unsigned n) { if (count < 16) trace[count] = n; ++count; }
void RhFile_VSyncProcess(void) { note(1); }
void RhMemCard_Act(void) { note(2); }
static void before_wait(void) { note(3); }
void dotr_wait_vblank(void) { note(4); }
uint64_t dotr_game_elapsed_us(void) { note(5); return hsync; }
static void before_display(void) { note(6); }
void dotr_native_game_wait(void);
int dotr_native_game_flip(void);
void dotr_game_wait_before_present(unsigned periods) { note(10+periods); }
int dotr_native_flip(unsigned bank) { note(20+bank); return 0; }
void dotr_game_clock_start(void) { note(7); }
void field_result(void);
void dotr_native_unsupported(const char *why) { (void)why; ++failures; field_result(); for(;;) {} }
static void check(int yes) { ++checks; if (!yes) ++failures; }
static void run(int skip, unsigned age, unsigned periods) {
    count = 0; hsync = age; frameSkipCounter = skip;
    dotr_native_game_wait();
    check(count == 4 + 3 * periods && !frameSkipCounter);
    check(trace[0] == 1 && trace[1] == 2 && trace[2] == 3);
    for (unsigned i = 0; i < periods; i++)
        check(trace[3 + 3*i] == 4 && trace[4 + 3*i] == 4 && trace[5 + 3*i] == 5);
    check(trace[3 + 3*periods] == 6);
}
__attribute__((noinline)) void field_result(void) { __asm__ volatile(""); }
int main(void) {
    screenState.before_wait = before_wait; screenState.before_display = before_display;
    run(0, 0, 1); run(1, 0, 2); run(2, 5000000, 1);
    for(int skip=0;skip<2;++skip) {
        frameSkipCounter = skip;
        count = 0;
        hsync = skip ? 50000 : 33000;
        check(dotr_native_game_flip()==skip+1);
        check(!frameSkipCounter && count==8);
        check(trace[0]==1 && trace[1]==2 && trace[2]==3 && trace[3]==11u+skip);
        check(trace[4]==6 && trace[5]==20u+skip && trace[6]==5 && trace[7]==7);
    }
    field_result(); return failures != 0;
}
