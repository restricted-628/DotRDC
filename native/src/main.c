#include <kos.h>
#include <dc/biosfont.h>
#include <dc/fs_iso9660.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "resident.h"
#include "dotr_pad.h"
#include "dotrdc_renderer.h"
#include "effect_overlay.h"
#include "campaign_map.h"
#include "custom_duel.h"
#include "campaign_flow.h"
#include "campaign_save.h"
#include "campaign_scene.h"
#include "practice.h"
#include "tutorial.h"
#include "audio.h"
#include "frame_pacer.h"
#include "maple_controls.h"
#include "render_cache.h"
#include "profile.h"
#if DOTR_RENDER_CACHE_MODE
#include <dc/cache.h>
static void render_cache_early(void) {
    /* KOS invokes this after default cache setup and DMA initialization,
     * before BSS, auto-init, threads, Maple, audio, or renderer users. */
    cache_write_ccr(CCR_ORA|CCR_OIX,dotr_render_cache_bits(DOTR_RENDER_CACHE_MODE));
}
KOS_INIT_EARLY(render_cache_early);
static bool render_cache_check(void) {
    uint32_t ccr=*(volatile uint32_t *)0xff00001c;
    if((ccr&(CCR_ORA|CCR_OIX|CCR_OCE))!=(dotr_render_cache_bits(DOTR_RENDER_CACHE_MODE)|CCR_OCE))return false;
#if DOTR_RENDER_CACHE_OCRAM
    volatile uint32_t *ram=(volatile uint32_t *)dotr_render_cache_address(DOTR_RENDER_CACHE_MODE);
    /* Distinct patterns across every word detect the silent bank alias that
     * would occur if the normal .ocram address were used with OIX enabled. */
    for(unsigned phase=0;phase<2;++phase) {
        for(unsigned i=0;i<DOTR_RENDER_CACHE_BYTES/4;++i)ram[i]=(i*0x9e3779b9u)^((phase?0xa5a5a5a5u:0x5a5a5a5au));
        for(unsigned i=0;i<DOTR_RENDER_CACHE_BYTES/4;++i)
            if(ram[i]!=((i*0x9e3779b9u)^(phase?0xa5a5a5a5u:0x5a5a5a5au)))return false;
    }
    for(unsigned i=0;i<DOTR_RENDER_CACHE_BYTES/4;++i)ram[i]=0;
    printf("DOTR CACHE RAM PASS mode=%u CCR=%08lx base=%08lx bytes=%u; target mapping only, no timing proof\n",
        DOTR_RENDER_CACHE_MODE,(unsigned long)ccr,(unsigned long)ram,DOTR_RENDER_CACHE_BYTES);
#else
    printf("DOTR CACHE POLICY PASS mode=%u CCR=%08lx OCRAM=disabled projection=main-RAM; no timing proof\n",
        DOTR_RENDER_CACHE_MODE,(unsigned long)ccr);
#endif
    return true;
}
#endif

KOS_INIT_FLAGS(INIT_DEFAULT);
static bool testing = true;
static bool title_seen;

void platform_fade(const u8 color[4]) {
    if(!testing) dotrdc_renderer_fade(color);
}

void platform_event(const char *event, int value) {
    if(!testing) { printf("DOTR %s %d\n", event, value); fflush(stdout); }
}
void platform_title(void) {
    if(testing) return;

    title_seen = true;
    puts("DOTR TITLE READY: recovered lSzGame_ActTitle, native Maple and PVR");
    fflush(stdout);
}
void platform_sound(int bank,int id) {
#if DOTR_LEGACY_AUDIO
    if(!testing)audio_effect(bank,id);
#else
    (void)bank;(void)id;
#endif
}
void platform_music(int id,int play) {
#if DOTR_LEGACY_AUDIO
    if(!testing)audio_music(id,play);
#else
    (void)id;(void)play;
#endif
}
bool platform_music_busy(void) {
#if DOTR_LEGACY_AUDIO
    return !testing&&audio_music_busy();
#else
    return false;
#endif
}
void platform_poll_audio(void) {
#if DOTR_LEGACY_AUDIO
    if(!testing)audio_frame();
#endif
}
void platform_draw(void) {
    if(!testing) {
        dotrdc_renderer_prepare(dotr_status());
        dotrdc_renderer_begin(dotr_status(), title_seen);
    }
}
void platform_loading(unsigned counter,unsigned alpha,unsigned text_alpha) {
    if(!testing)dotrdc_renderer_loading(counter,alpha,text_alpha);
}
void platform_flip(void) {
    if(!testing) dotrdc_renderer_finish();
}

static dotr_pad_sample_t read_pad(unsigned port) {
    static maple_controls_t controls[DOTR_PAD_COUNT];
    maple_device_t *device = maple_enum_dev(port, 0);
    if (device && !(device->info.functions & MAPLE_FUNC_CONTROLLER)) device = NULL;
    cont_state_t *state=device?maple_dev_status(device):NULL;
    maple_input_t sample={0};
    maple_context_t context=MAPLE_MENU;unsigned flags=0;
    int mode=dotr_status().mode;
    if(port==0&&((mode==DOTR_CAMPAIGN&&campaign_map_state()->active&&campaign_map_state()->panel==MAP_DECK)||
                (mode==DOTR_CUSTOM&&custom_duel_state()->editing)))context=MAPLE_DECK;
    if(port==0&&mode==DOTR_DUEL&&practice_state()->active) {
        const practice_state_t *p=practice_state();const tutorial_state_t *t=tutorial_state();
        context=p->inspect||t->control==TUTORIAL_INFO?MAPLE_DETAILS:p->grave?MAPLE_GRAVE:
            t->control==TUTORIAL_MOVE?MAPLE_SELECTED:t->control==TUTORIAL_BOARD?MAPLE_BOARD:MAPLE_DUEL_OTHER;
        if(t->selected_unit<11)flags=t->units[SzDuel_GetTurnOwner()][t->selected_unit].flags;
    }
    if(state) {
        sample.connected=true;sample.joyx=state->joyx;sample.joyy=state->joyy;
        sample.left=state->ltrig;sample.right=state->rtrig;
        if(state->buttons&CONT_A)sample.buttons|=MAPLE_A;
        if(state->buttons&CONT_B)sample.buttons|=MAPLE_B;
        if(state->buttons&CONT_X)sample.buttons|=MAPLE_X;
        if(state->buttons&CONT_Y)sample.buttons|=MAPLE_Y;
        if(state->buttons&CONT_START)sample.buttons|=MAPLE_START;
        if(state->buttons&CONT_DPAD_UP)sample.directions|=DOTR_UP;
        if(state->buttons&CONT_DPAD_DOWN)sample.directions|=DOTR_DOWN;
        if(state->buttons&CONT_DPAD_LEFT)sample.directions|=DOTR_LEFT;
        if(state->buttons&CONT_DPAD_RIGHT)sample.directions|=DOTR_RIGHT;
    }
    return (dotr_pad_sample_t){
        .buttons = maple_controls_sample(&controls[port],sample,context,flags),
        .stick_x = sample.joyx,
        .stick_y = sample.joyy,
        .connected = sample.connected,
    };
}
int main(int argc, char **argv) {
    (void)argc; (void)argv;
    puts("DOTR RESIDENT BOOT: decomp c2096825, KOS native startup");
#if DOTR_RENDER_CACHE_MODE
    /* This candidate keeps the mode for its whole lifetime. Exit through
     * hardware reboot after KOS retirement, never return a split cache to a
     * loader or toggle modes while audio/Maple DMA may still be active. */
    arch_set_exit_path(ARCH_EXIT_REBOOT);
    if(!render_cache_check()) {puts("DOTR CACHE RAM FAIL: renderer not started");return 1;}
#endif
    if(!dotrdc_renderer_cache_check()) {perror("DOTR renderer workspace");return 1;}
    if(fs_iso9660_set_backend(FS_ISO9660_BACKEND_DIRECT) < 0) {
        perror("DOTR direct ISO9660"); return 1;
    }
#if DOTR_EFFECT_OVERLAYS
    if(!effect_overlays_init()) {perror("DOTR overlay slots");return 1;}
    if(effect_overlays_selftest())return 1;
#endif
    if(dotr_selftest() || campaign_map_selftest() || campaign_flow_selftest() || practice_selftest() || duel_core_selftest() || tutorial_selftest()) return 1;
    testing = false;
    campaign_save_enable();
#if DOTR_LEGACY_AUDIO
    audio_init();
#endif
    if(!dotrdc_renderer_init()) return 1;
    printf("DOTR providers: opening, C400/C401, introduction, menus, campaign map and current practice lesson active; native PVR lists, compact VQ, idle skinning, prepared lighting and shadows; legacy_audio=%d; DCo_overlays=%d; full battle motions and source effect parity remain incomplete\n", DOTR_LEGACY_AUDIO, DOTR_EFFECT_OVERLAYS);
    dotr_boot();
    dotr_random_seed((u32)time(NULL)^(u32)timer_us_gettime64());
#if DOTR_PRACTICE_SMOKE
#if DOTR_PRACTICE_SMOKE == 1
    practice_request();
    SzGame_SetMode(DOTR_DUEL,0);
#else
    if(!practice_request_lesson(DOTR_PRACTICE_SMOKE-1))return 1;
    SzGame_SetMode(DOTR_TITLE,0);
    SzGame_Push(DOTR_DUEL,0);
#endif
    printf("DOTR DIAGNOSTIC: direct practice entry lesson=%u\n",practice_state()->lesson+1);
#endif
    uint64_t previous=timer_us_gettime64();frame_pacer_t pacing={.deadline=previous};
    for(;;) {
        uint64_t now=timer_us_gettime64();unsigned wait=frame_pacer_wait_ms(&pacing,now);
        if(wait) {thd_sleep(wait);continue;}
        uint64_t elapsed=now-previous;previous=now;
        campaign_scene_elapsed(elapsed>100000?100000:(unsigned)elapsed);
        practice_elapsed(elapsed>100000?100000:(unsigned)elapsed);
        dotr_pad_sample_t samples[DOTR_PAD_COUNT];
        for (unsigned port = 0; port < DOTR_PAD_COUNT; ++port) samples[port] = read_pad(port);
        /* The PS2 Main_LoopProc advances its game PRNG each frame. */
        (void)func_0019A5C8();
        dotr_frame_with_pads(samples);
        /* Loading presentation advances independently; do not catch up game
         * animation or cloud motion with time spent waiting for disc assets. */
        uint64_t loading_us=dotrdc_renderer_take_loading_us();previous+=loading_us;
        frame_pacer_finish(&pacing,timer_us_gettime64(),loading_us);
    }
}
