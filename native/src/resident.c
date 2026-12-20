/* Native services for the first recovered resident-code slice.
 * Boot-check, title and the covered opening narration are admitted. Other engine systems
 * have no live objects here; this does not implement their full APIs. */
#include "resident.h"
#include "dotr_pad.h"
#include "practice.h"
#include "profile.h"
#include "opening.h"
#include "dialogue.h"
#include "campaign_scene.h"
#include "campaign_map.h"
#include "campaign_save.h"
#include "campaign_deck.h"
#include "custom_duel.h"
#include "loading_screen.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

struct DotrMovieOperationsStatePrefix_1ac700 D_00317250_1ac700;
Entry_0031C050 fadeSlots[2];
const char D_002BE80F_b[] = "MOVIE";
static int memory_job;
static campaign_save_status_t load_status;
campaign_save_status_t campaign_save_load_status(void) {return load_status;}
static bool models[84], files_busy, bgm_busy, scene_pending;
_Static_assert(sizeof(gameState) == 0x230, "recovered game-state layout");
_Static_assert(sizeof(Entry_0031C050) == 12, "recovered fade slot layout");
_Static_assert(offsetof(struct DotrMovieOperationsStatePrefix_1ac700, field_224) == 0x224, "title offset");
_Static_assert(offsetof(struct DotrMovieOperationsStatePrefix_1ac700, field_222) == 0x222, "stack offset");

void RhMem_FillMemory(void *dest, int value, size_t count) { memset(dest, value, count); }
void dotr_set_provider_busy(bool file_requests, bool bgm) { files_busy = file_requests; bgm_busy = bgm; }

void dotr_boot(void) {
    practice_reset();
    memset(models, 0, sizeof(models));
    dotr_profile_init(1);
    dotr_pad_reset();
    files_busy = bgm_busy = scene_pending = false;
    memory_job = -1;
    SzFade_Init();
    SzGame_Init();
    SzGame_SetMode(DOTR_MEMCHECK, 0);
    /* Main_Init's recovered boot fade sequence, after the admitted mode starts. */
    SzFade_Entry(1, 0, 1, 0, 90, NULL);
    SzFade_SetKillFlag(1);
    SzFade_SetPauseFlag(1, 1);
    platform_event("BOOT_MODE", DOTR_MEMCHECK);
}

void dotr_frame_with_pads(const dotr_pad_sample_t samples[DOTR_PAD_COUNT]) {
    dotr_pad_submit(samples);
    Main_LoopProc();
}
void dotr_frame(unsigned buttons) {
    const dotr_pad_sample_t samples[DOTR_PAD_COUNT] = {{.buttons = buttons, .connected = true}};
    dotr_frame_with_pads(samples);
}
dotr_status_t dotr_status(void) {
    int mode = (int)SzGame_GetMode(1);
    int rest = SzFade_GetRestCount(0);
    return (dotr_status_t){mode, memory_job, gameState.field_220, rest < 0 ? 0 : rest,
        (unsigned)D_00317254, gameState.field_225, gameState.field_224,
        gameState.field_226, gameState.field_22f.field_1 != 0,
        (memory_job >= 0 && memory_job != 6) || (mode != DOTR_TITLE && mode != DOTR_MEMCHECK && mode != DOTR_CAMPAIGN && mode!=DOTR_CUSTOM && !(mode==DOTR_DUEL && practice_state()->active))};
}

/* Admitted subset of SzGame_ModeInit/Term/ComInit. The recovered SetMode
 * controls their ordering and param-dependent preservation. Unsupported engine
 * subsystems are never constructed and have no objects to tear down here. */
void SzGame_ComInit(void) { memset(models, 0, sizeof(models)); platform_event("MODE_COMMON", 0); }
void SzGame_ModeTerm(s32 mode) {
    platform_event("MODE_TERM", mode);
    if(mode == DOTR_MEMCHECK) lSzGame_TermMemCheck();
    else if(mode == DOTR_TITLE) lSzGame_TermTitle();
    else if(mode == DOTR_CAMPAIGN) {
        const practice_state_t *practice=practice_state();
        if(!(practice->requested&&(practice->origin==PRACTICE_HELP||practice->origin==CAMPAIGN_MATCH)))
            campaign_scene_shutdown();
    }
    else if(mode == DOTR_DUEL) practice_mode_leave();
}
void SzGame_ModeInit(int mode) {
    scene_pending=true; /* Native file/VRAM preparation retires in Main_Draw. */
    platform_event("MODE_INIT", mode);
    if(mode == DOTR_MEMCHECK) lSzGame_InitMemCheck();
    else if(mode == DOTR_TITLE) {
        /* Original ModeInit passes the mode's value at 0x138, not the stack param. */
        lSzGame_InitTitle(((s32 *)((u8 *)&gameState + 0x138))[mode]);
        platform_title();
    } else if(mode == DOTR_CAMPAIGN) {if(!campaign_save_resume()&&!practice_resume_campaign())opening_init();}
    else if(mode == DOTR_CUSTOM) { /* Settings stay live while a match owns mode 1. */ }
    else if(mode == DOTR_DUEL && practice_state()->requested) {if(!practice_init())abort();}
    else platform_event("MODE_UNIMPLEMENTED", mode);
}

/* Native admitted-mode adaptation of szgame.c:1752 (ModeAct). Preserve its
 * three loading phases and two fade slots. Model/duel/debug activity is not
 * admitted. The completed transition block is from DEBUGMENU at lines 316-324. */
void SzGame_ModeAct(void) {
    unsigned pressed = (unsigned)SzPad_Check(0, 0, -1);
    int event = (int)SzGame_GetMode(0);
    switch(gameState.field_22c.field_4) {
    case 3:
        if(files_busy||scene_pending) return;
        if(gameState.field_190) SzGame_ReqBGM(event, 1);
        if(gameState.field_22e.field_4) gameState.field_228 = (s8)0x80;
        --gameState.field_22c.field_4;
        return;
    case 2:
        if(displayControlFlags.enabled && (bgm_busy||platform_music_busy())) return;
        --gameState.field_22c.field_4;
        return;
    case 1:
        if((u8)gameState.field_228) return;
        SzFade_SetPauseFlag(1, 0);
        gameState.field_00c = 0;
        break;
    }
    if(SzFade_IsDoing(1)) return;
    if(event == -2) {
        if(SzGame_ActMemCardProc() >= 0) return;
        if(SzFade_GetRestCount(0) == 0) {
            int depth = (int)modeIndex + gameState.field_221;
            assert(depth >= 0 && depth < 8);
            SzGame_SetMode(gameState.field_220, gameState.field_221);
            SzFade_SetKillFlag(0);
            SzFade_Destroy(1);
            SzFade_Entry(1, 0, 1, 0, 60, NULL);
            SzFade_SetKillFlag(1);
            SzFade_SetPauseFlag(1, 1);
            platform_event("MODE", (int)SzGame_GetMode(1));
        }
    } else if(event == DOTR_MEMCHECK) lSzGame_ActMemCheck();
    else if(event == DOTR_TITLE) lSzGame_ActTitle();
    else if(event == DOTR_CUSTOM) custom_duel_act(pressed,(unsigned)SzPad_Check(0,2,-1));
    else if(event == DOTR_CAMPAIGN) {
        unsigned held=(unsigned)SzPad_Check(0,1,-1);
        if((pressed & DOTR_CANCEL) && campaign_map_state()->active && !campaign_map_owns_cancel()) SzGame_Pop();
        else {opening_act(pressed,held);campaign_map_act(pressed,held);
            if(campaign_map_state()->flow.phase==CAMPAIGN_FLOW_COMPLETE) {
                SzGame_SetMenuNum(10,1);SzGame_Pop();return;
            }
            campaign_map_launch_encounter();
            if(practice_state()->requested)SzGame_Push(DOTR_DUEL,0);
        }
    } else if(event == DOTR_DUEL && practice_state()->active) {
        if (!practice_advance()) {
            unsigned keys = practice_state()->grave || practice_state()->inspect
                ? (unsigned)SzPad_Check(0, 2, -1) : pressed;
            practice_act(keys);
        }
    }
    else if(pressed & DOTR_CANCEL) {
        /* Development endpoint: return using the real stack and fade lifecycle. */
        SzGame_Pop();
    }
}

static struct {int bank,id;} pending_sounds[32];
static unsigned pending_count;
static bool sound_transaction;
void sound_begin(void) {pending_count=0;sound_transaction=true;}
void sound_end(bool commit) {
    sound_transaction=false;
    if(commit)for(unsigned i=0;i<pending_count;++i)platform_sound(pending_sounds[i].bank,pending_sounds[i].id);
    pending_count=0;
}
void SzSound_PlaySE(s32 bank, s32 id) {
    if(!sound_transaction)platform_sound(bank,id);
    else if(pending_count<32) {pending_sounds[pending_count].bank=bank;pending_sounds[pending_count++].id=id;}
}
void SzSound_VSync(void) { platform_poll_audio(); }
s32 SzSound_IsStandby(void) { return 0; } /* Startup SE sequencing deferred to audio owner. */
s32 SzSound_IsPlaySE(void) { return 0; }
void SzSound_SetOutput(s32 output) { platform_event("AUDIO_OUTPUT_REQUEST", output); }
void SzGame_ReqBGM(s32 current, s32 param) { int mode=current%1000;
    if(mode==-1||mode==-2)platform_music(-1,0);
    else if(mode==10)platform_music(2,param);
    else if(mode==DOTR_DUEL)platform_music(practice_state()->origin==CUSTOM_MATCH?40:
        practice_state()->origin==CAMPAIGN_MATCH?8:7,param);
    else if(mode==DOTR_CUSTOM)platform_music(3,param);
    else if(mode==0)platform_music(7,param);
    platform_event("BGM_REQUEST", current); }
void func_001AAAF0_1ac700(int current, int param) { SzGame_ReqBGM(current, param); }
char *func_00197548_b(const char *label) { (void)label; return NULL; } /* KOSdec movie provider pending. */
void SzGame_InitMemCardProc(s32 job) {
    memory_job = job;
    load_status=CAMPAIGN_SAVE_IDLE;
    platform_event(job==6?"BOOT_VMU_CHECK_DEFERRED":job==0?"VMU_LOAD_REQUEST":"VMU_JOB_UNIMPLEMENTED",job);
}
s32 SzGame_ActMemCardProc(void) {
    if(memory_job == 6) { memory_job = -1; return -1; }
    if(memory_job < 0) return -1;
    if(SzPad_Check(0, 0, DOTR_CANCEL)) { memory_job = -1; return 2; }
    if(memory_job==0&&load_status==CAMPAIGN_SAVE_IDLE) {
        load_status=campaign_save_read();
        if(load_status==CAMPAIGN_SAVE_OK) {memory_job=-1;return 1;}
    }
    if(memory_job==3&&load_status==CAMPAIGN_SAVE_IDLE) {
        const void *profile=SzData_GetData(0);
        bool ready=campaign_deck_ready(profile,campaign_deck_active(profile));
        if(!ready) {
            load_status=campaign_save_read();
            ready=load_status==CAMPAIGN_SAVE_OK&&campaign_save_restore_profile();
        }
        if(ready) {custom_duel_open();memory_job=-1;return 1;}
    }
    return 0; /* Never fabricate a successful save/load result. */
}
void SzModel_SetDrawFlag(s32 index, s32 on) { assert(index >= 0 && index < 84); models[index] = on != 0; }
void SzFade_Draw(s32 alpha, uintptr_t color, s32 z) {
    (void)alpha; (void)z;
    platform_fade((const u8 *)color);
}
void func_001FCC70_b(int a, int b, int c, int d, int length, int color) {
    (void)color; SzFade_Entry(a, b, (u8)c, (u8)d, (u8)length, NULL);
}
/* Title-only admission: no asynchronous file, camera or unit requests exist yet. */
void SzFile_DoRequest(void) {}
void SzView_DoRequest(s32 a, s32 b) { (void)a; (void)b; }
void SzDuel_DoUnitRequest(void) {}
void Main_Draw(void) {
    platform_draw();
    scene_pending=false; /* Renderer preparation includes retired texture DMA. */
    SzFade_DispAll();
    dotr_loading_draw();
}
bool dotr_loading_active(void) {
    return gameState.field_22e.field_4&&(gameState.field_22c.field_4>=3||(u8)gameState.field_228);
}
static void loading_draw(bool hold) {
    if(!dotr_loading_active())return;
    unsigned wait=(u8)gameState.field_228,counter=(unsigned)gameState.field_00c;
    unsigned alpha=loading_alpha(counter,wait);
    platform_loading(counter,alpha,loading_text_alpha(alpha,(u8)gameState.field_229));
    int pulse=(u8)gameState.field_229+gameState.field_22c.field_2*4;
    gameState.field_229=(u8)pulse;
    if(pulse<=0||pulse>=128)gameState.field_22c.field_2=-gameState.field_22c.field_2;
    if(wait&&!hold)gameState.field_228=(s8)(wait>=4?wait-4:0);
    ++gameState.field_00c;
}
void dotr_loading_draw(void) {loading_draw(false);}
/* Asset preparation must not consume the fade-out before the destination
 * scene is ready to appear underneath it. Only the loading artwork animates. */
void dotr_loading_pump(void) {loading_draw(true);}
s32 RhBase_FlipBuffer(void) { platform_flip(); return 1; }
s32 Main_VSync(void) { return 0; }
