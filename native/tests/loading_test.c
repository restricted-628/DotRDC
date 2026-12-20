#include <assert.h>
#include <stdio.h>
#include "loading_screen.h"
#include "frame_pacer.h"
int main(void) {
    frame_pacer_t clock={0};
    for(unsigned i=0;i<3000;++i) {
        uint64_t start=clock.deadline;
        assert(!frame_pacer_wait_ms(&clock,start));
        frame_pacer_finish(&clock,start+10000,0);
        assert(frame_pacer_wait_ms(&clock,start+10000)==24);
    }
    assert(clock.deadline==100000000); /* no fractional-period drift */
    uint64_t before=clock.deadline;frame_pacer_finish(&clock,before+2010000,2000000);
    assert(clock.deadline==before+2033333&&frame_pacer_wait_ms(&clock,before+2010000)==24);
    frame_pacer_finish(&clock,before+4000000,0);
    assert(clock.deadline==before+4000000); /* late frame: no catch-up debt */

    assert(loading_cell_count(0)==0&&loading_cell_count(559)==559);
    assert(loading_cell_count(560)==560&&loading_cell_count(99999)==560);
    loading_cell_t c=loading_cell(560,0);assert(c.page==0&&c.x==5&&c.y==4);
    c=loading_cell(561,0);assert(c.page==1);
    c=loading_cell(561,1);assert(c.page==0);
    c=loading_cell(2800,559);assert(c.page==4&&c.x==617&&c.y==412);
    c=loading_cell(2801,0);assert(c.page==0);
    c=loading_cell(560,279);assert(c.x==617&&c.y==172);
    c=loading_cell(560,280);assert(c.x==5&&c.y==244);
    assert(loading_alpha(0,0)==0&&loading_alpha(127,0)==127);
    assert(loading_alpha(128,0)==128&&loading_alpha(900,0)==128);
    assert(loading_alpha(900,4)==4);
    assert(loading_text_alpha(128,0)==64&&loading_text_alpha(128,64)==128);
    assert(loading_text_alpha(4,0)==2&&loading_text_alpha(4,128)==4);
    assert(loading_pulse(0)==0&&loading_pulse(32)==128&&loading_pulse(63)==4);
    puts("DOTR LOADING HOST PASS pacing30Hz=1 loading_excluded=1 no_catchup=1 page seams, five-page wrap, central text gap, alpha and pulse");
}
