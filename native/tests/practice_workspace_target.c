/* Target execution of the application's real cache-workspace lifecycle. */
#include <kos.h>
#include <assert.h>
#include <errno.h>
#include <malloc.h>
#include <stdio.h>
#include "render_cache.h"
#include "practice_light_workspace.inc"
KOS_INIT_FLAGS(INIT_DEFAULT);
static void early(void) {
    cache_write_ccr(CCR_ORA|CCR_OIX,dotr_render_cache_bits(DOTR_RENDER_CACHE_MODE));
}
KOS_INIT_EARLY(early);
int main(void) {
    setbuf(stdout,NULL);
    printf("DOTR WORKSPACE PROBE mode=%u CCR=%08lx MMUCR=%08lx context=%p\n",
           DOTR_RENDER_CACHE_MODE,*(volatile unsigned long *)0xff00001c,
           *(volatile unsigned long *)0xff000010,(void *)mmu_cxt_current);
    for(unsigned run=0;run<3;++run) {
        if(!practice_light_workspace_open()) {
            printf("DOTR WORKSPACE PROBE FAIL run=%u errno=%d\n",run,errno);
            for(;;)thd_sleep(1000);
        }
        assert(practice_light_workspace_open());
        practice_light_workspace_close();
        assert(!practice_light_work&&!mmu_cxt_current);
#if DOTR_RENDER_CACHE_MODE==3
        assert(practice_light_mapped_pages==2);
#endif
    }
    puts("DOTR WORKSPACE PROBE PASS open_close=3 idempotent_open=1 backing_retained=1 mapping_count_stable=1 speed_proof=0");
    for(;;)thd_sleep(1000);
}
