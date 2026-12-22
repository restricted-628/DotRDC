/* Real KOS clock conversion and game boot defaults; only the clock source
 * and environment writer are controlled. No renderer or emulated GS. */
#include <arch/timer.h>
#include <string.h>
#include "dreamcast/game_clock.h"
#include "dreamcast/file_disc.h"

static timer_val_t now;
static unsigned vbl, passes;
int pvr_get_vbl_count(void) { return (int)vbl; }
void thd_pass(void) { ++vbl; ++passes; }
static unsigned calls, refuse;
volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) ++failures; } while (0)

timer_val_t __dreamcast_get_ticks(void) { return now; }
static void advance_to(uint64_t us) {
    now.secs = 17 + us / 1000000;
    now.ticks = ((us % 1000000)*1000+79)/80;
}
int setenv(const char *key,const char *value,int replace) {
    static const char *const keys[]={"HOME","DBDIR","SDDIR","MENU"};
    CHECK(calls<4 && !strcmp(key,keys[calls]) && replace==1);
    CHECK(!strcmp(value,calls<3?".":"ENABLE"));
    return calls++==refuse ? -1 : 0;
}
__attribute__((noinline)) void core_result(void) { __asm__ volatile(""); }
int main(void) {
    advance_to(0); vbl=UINT32_MAX; dotr_game_clock_start();
    dotr_game_wait_before_present(1);
    CHECK(passes==1 && vbl==0);
    dotr_game_wait_before_present(1);
    CHECK(passes==1);
    dotr_game_wait_before_present(2);
    CHECK(passes==3);
    advance_to(150000);
    dotr_game_wait_before_present(4);
    CHECK(passes==3);
    advance_to(0); vbl=UINT32_MAX; dotr_game_clock_start();
    dotr_game_present_queued();
    dotr_game_wait_before_present(1);
    CHECK(passes==5 && vbl==1);
    dotr_game_wait_before_present(1);
    CHECK(passes==5);
    dotr_game_clock_start(); vbl += 3;
    dotr_game_present_queued();
    dotr_game_wait_before_present(1);
    CHECK(passes==5);
    dotr_game_clock_start();
    dotr_game_wait_before_present(1);
    CHECK(passes==6);
    advance_to(0); dotr_game_clock_start();
    unsigned limits[]={520,1040,1560,540,12000};
    for(unsigned i=0;i<5;i++) {
        uint64_t edge=((uint64_t)(limits[i]+1)*4004+62)/63;
        for(int n=-1;n<=1;n++) {
            advance_to(edge+n);
            CHECK(dotr_game_elapsed_us()==edge+n);
            int past=i<3 ? dotr_game_wait_expired(i+1) :
                     i==3 ? dotr_game_frame_ticks()==2 : dotr_ai_time_expired();
            CHECK(past==(n>=0));
        }
    }
    advance_to(4200000); /* Past the EE 16-bit counter wrap. */
    CHECK(dotr_ai_time_expired() && dotr_game_wait_expired(3) && dotr_game_frame_ticks()==2);
    advance_to(UINT64_C(5000000000));
    CHECK(dotr_game_elapsed_us()==UINT64_C(5000000000) && dotr_ai_time_expired());
    dotr_game_clock_start();
    CHECK(!dotr_ai_time_expired() && dotr_game_frame_ticks()==1);
    for(refuse=0;refuse<=4;refuse++) {
        calls=0;
        CHECK((dotr_game_start_environment()==0)==(refuse==4));
        CHECK(calls==(refuse<4?refuse+1:4));
    }
    core_result(); return !!failures;
}
