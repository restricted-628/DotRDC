/* Standalone target probe. One boot per cache mode; never changes CCR after
 * startup. Host packet tests cannot establish the RAM mapping or SH-4 math. */
#include <kos.h>
#include <dc/cache.h>
#include <dc/biosfont.h>
#include "render_cache.h"
#include "practice_view.h"
#include "practice_shadow.h"
#define main projection_check_main
#include "render_cache_test.c"
#undef main
KOS_INIT_FLAGS(INIT_DEFAULT);
static void probe_early(void) {
    cache_write_ccr(CCR_ORA|CCR_OIX,dotr_render_cache_bits(DOTR_RENDER_CACHE_MODE));
}
KOS_INIT_EARLY(probe_early);
static void math_check(void) {
    for(unsigned i=0;i<128;++i)for(unsigned order=0;order<4;++order) {
        float a=.013f*i-.7f,b=.007f*i+.2f,c=.021f*i-1.1f;
        shz_mat4x4_t expected,actual;
        shz_xmtrx_init_translation(3,4,5);shz_xmtrx_scale(2,3,4);
        switch(order) {
            case 0:shz_xmtrx_rotate_x(a);shz_xmtrx_rotate_y(b);shz_xmtrx_rotate_z(c);break;
            case 1:shz_xmtrx_rotate_z(a);shz_xmtrx_rotate_y(b);shz_xmtrx_rotate_x(c);break;
            case 2:shz_xmtrx_rotate_z(a);shz_xmtrx_rotate_x(b);shz_xmtrx_rotate_y(c);break;
            default:shz_xmtrx_rotate_y(a);shz_xmtrx_rotate_x(b);shz_xmtrx_rotate_z(c);break;
        }
        shz_xmtrx_store_4x4(&expected);
        shz_xmtrx_init_translation(3,4,5);shz_xmtrx_scale(2,3,4);
        switch(order) {
            case 0:shz_xmtrx_rotate_xyz(a,b,c);break;
            case 1:shz_xmtrx_rotate_zyx(a,b,c);break;
            case 2:shz_xmtrx_rotate_zxy(a,b,c);break;
            default:shz_xmtrx_rotate_yxz(a,b,c);break;
        }
        shz_xmtrx_store_4x4(&actual);
        for(unsigned k=0;k<16;++k)assert(fabsf(((float *)&actual)[k]-((float *)&expected)[k])<.003f);
    }
    puts("DOTR SH4ZAM TARGET PASS Euler_composition_cases=512 translation_preserved=1");
}
int main(void) {
    arch_set_exit_path(ARCH_EXIT_REBOOT);
    uint32_t ccr=*(volatile uint32_t *)0xff00001c;
    assert((ccr&(CCR_ORA|CCR_OIX|CCR_OCE))==(dotr_render_cache_bits(DOTR_RENDER_CACHE_MODE)|CCR_OCE));
    uintptr_t address=dotr_render_cache_address(DOTR_RENDER_CACHE_MODE);
    if(address) {
        volatile uint32_t *ram=(volatile uint32_t *)address;
        for(unsigned phase=0;phase<4;++phase) {
            for(unsigned i=0;i<2048;++i)ram[i]=(i*0x9e3779b9u)^(0xa5a5a5a5u*phase);
            for(unsigned i=0;i<2048;++i)assert(ram[i]==((i*0x9e3779b9u)^(0xa5a5a5a5u*phase)));
        }
    }
    math_check();assert(!projection_check_main());
    printf("DOTR CACHE TARGET PASS mode=%u CCR=%08lx OCRAM=%08lx projection_packet_parity=1 timing=unmeasured\n",
        DOTR_RENDER_CACHE_MODE,(unsigned long)ccr,(unsigned long)address);fflush(stdout);
    char message[80];snprintf(message,sizeof(message),"DotR cache probe PASS: mode %u",DOTR_RENDER_CACHE_MODE);
    bfont_draw_str(vram_s,640,true,message);
    for(;;)thd_sleep(1000);
}
