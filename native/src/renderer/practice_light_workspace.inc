/* One application-lifetime CPU workspace. No PVR/DMA source or fiber stack.
 * OIX uses two pinned, cached 4 KiB translations in the alternate A25 half;
 * standard cache uses the same backing and identical lighting batches.
 * KOS static mappings live until MMU shutdown, so their backing must too. */
#include <arch/mmu.h>
#include <dc/cache.h>
#include "practice_lighting.h"
static uint8_t practice_light_backing[PRACTICE_LIGHT_WORK_BYTES] __attribute__((aligned(8192)));
static practice_light_work_t *practice_light_work;
enum {PRACTICE_LIGHT_VIRTUAL=0x02000000};
#if DOTR_RENDER_CACHE_MODE==3
static unsigned practice_light_mapped_pages;
/* Avoid GCC's register-pressure failure when eight cache-asm operands all
 * become constant addresses inside the initialization transaction. */
static __attribute__((noinline)) void practice_light_purge(uintptr_t address,size_t bytes) {
    dcache_purge_range(address,bytes);
}
#endif
static void practice_light_workspace_close(void) {
    /* Called after the last CPU batch and render-ticket fence. The two static
     * translations/backing remain owned; reopening does not consume more TLB
     * slots. Never free or reuse memory still named by a pinned translation. */
#if DOTR_RENDER_CACHE_MODE==3
    if(practice_light_work)practice_light_purge((uintptr_t)practice_light_work,PRACTICE_LIGHT_WORK_BYTES);
#endif
    practice_light_work=NULL;
}
static bool practice_light_workspace_open(void) {
    if(practice_light_work)return true;
    const char *stage="MMU admission";
    volatile uint32_t *alias=(void *)practice_light_backing;
#if DOTR_RENDER_CACHE_MODE==3
    /* These KOS static translations use ASID zero. This application's
     * kernel threads execute from P1 and own no process address spaces. */
    if(!mmu_enabled()||mmu_cxt_current||(*(volatile uint32_t *)0xff000000&255)) {
        errno=EBUSY;goto fail;
    }
    uintptr_t physical=(uintptr_t)practice_light_backing&0x1fffffff;
    if(physical<0x0c000000u||physical>0x0d000000u-PRACTICE_LIGHT_WORK_BYTES||(physical&8191)) {
        errno=EINVAL;goto fail;
    }
    if(!practice_light_mapped_pages)
        practice_light_purge((uintptr_t)practice_light_backing,PRACTICE_LIGHT_WORK_BYTES);
    stage="static page map";
    while(practice_light_mapped_pages<2) {
        unsigned offset=practice_light_mapped_pages*4096;
        if(mmu_page_map_static(PRACTICE_LIGHT_VIRTUAL+offset,physical+offset,
                               PAGE_SIZE_4K,MMU_KERNEL_RDWR,true))goto fail;
        ++practice_light_mapped_pages;
    }
    alias=(void *)PRACTICE_LIGHT_VIRTUAL;
    stage="alias coherency";
    const volatile uint32_t *uncached=(void *)(physical|0xa0000000u);
    for(unsigned i=0;i<PRACTICE_LIGHT_WORK_BYTES/4;++i)alias[i]=0x754d239bu^(i*0x9e3779b9u);
    practice_light_purge((uintptr_t)alias,PRACTICE_LIGHT_WORK_BYTES);
    for(unsigned i=0;i<PRACTICE_LIGHT_WORK_BYTES/4;++i)
        if(uncached[i]!=(0x754d239bu^(i*0x9e3779b9u))) {errno=EIO;goto fail;}
    printf("DOTR OIX LIGHT WORKSPACE mapped=1 virtual=%08lx physical=%08lx bytes=8192 batch=128 pinned_pages=%u mapping_check=PASS timing_proof=0\n",
           (unsigned long)PRACTICE_LIGHT_VIRTUAL,(unsigned long)physical,practice_light_mapped_pages);
#else
    (void)stage;
    printf("DOTR LIGHT WORKSPACE mapped=0 bytes=8192 batch=128 cache_mode=%u\n",DOTR_RENDER_CACHE_MODE);
#endif
    /* Ordinary stores also avoid the SDK's optional SQ/movca memory paths. */
    for(unsigned i=0;i<PRACTICE_LIGHT_WORK_BYTES/4;++i)alias[i]=0;
    practice_light_work=(void *)alias;
    return true;
#if DOTR_RENDER_CACHE_MODE==3
fail:
    printf("DOTR LIGHT WORKSPACE FAIL stage=%s errno=%d\n",stage,errno);
    return false;
#endif
}
