/* main() and the main loop: starts every system, then runs and draws each frame. */

#include "common.h"
#ifdef DOTR_DREAMCAST
#include "dreamcast/native_scene.h"
#include "dreamcast/model_frame.h"
#include "dreamcast/maple_controls.h"
#include "dreamcast/duel_card_draw.h"
#include "dreamcast/save_presentation.h"
#include "dreamcast/title.h"
#include "dreamcast/game_clock.h"
#include "dreamcast/loading.h"
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
#include "dreamcast/campaign_map_mode.h"
#endif
#include "dreamcast/file_disc.h"
#include "dreamcast/sound_transition.h"
#ifdef DOTR_DATA_AFS
#include "dreamcast/data_afs.h"
#endif
#ifdef DOTR_SECTL_AFS
#include "dreamcast/sectl_archive.h"
#endif
#include <errno.h>
#ifdef DOTR_DCO_SHARED_WINDOW
#include "shared_effect_window.h"
#endif
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
#include "media_executor.h"
#include "dreamcast/bgm.h"
#include "dreamcast/bgm_workers.h"
#include <stdbool.h>

static struct dotr_media_executor *game_media;
static bool game_media_closing;

struct dotr_media_executor *dotr_main_media_start(const struct dotr_media_stack *stacks) {
    if (game_media || game_media_closing) {
        errno = EBUSY;
        return NULL;
    }
    game_media = dotr_media_executor_create(stacks);
    return game_media;
}

static int dotr_start_game_media(void) {
    const struct dotr_media_stack stacks[DOTR_MEDIA_SERVICES] = {
        [DOTR_MEDIA_ADX] = dotr_bgm_media_stack()
    };
    struct dotr_media_executor *executor = dotr_main_media_start(stacks);
    if (!executor || dotr_bgm_set_media_executor(executor) < 0) {
        return -(errno ? errno : EIO);
    }
    return 0;
}

static int dotr_drain_game_media(void) {
    if (dotr_bgm_stop() < 0 || dotr_bgm_set_media_executor(NULL) < 0)
        goto pending;
    return 1;
pending:
    if (errno == EBUSY || errno == EAGAIN || errno == ETIMEDOUT)
        return 0;
    return -(errno ? errno : EIO);
}
#endif
#endif

/* The program: starts everything (Main_Init), runs the main loop until it ends, then shuts down. */
s32 main(void) {
#ifndef DOTR_DREAMCAST
    asm {
        la sp, D_912000
    }
#endif
    SzMem_Init();
#ifdef DOTR_DREAMCAST
    if (dotr_game_start_environment() < 0) return 1;
#else
    func_0019B0F8((s32)D_002B8F00, (s32)D_002B8F05, 1);
    func_0019B0F8((s32)D_002B8F07, (s32)D_002B8F05, 1);
    func_0019B0F8((s32)D_002B8F0D, (s32)D_002B8F05, 1);
    func_0019B0F8((s32)D_002B8F13, (s32)D_002B8F18, 1);
    func_0019B0F8((s32)D_002B8F1F, (s32)D_002B8F18, 1);
    func_0019B0F8((s32)D_002B8F27, (s32)D_002B8F18, 1);
    func_0019B0F8((s32)D_002B8F2C, (s32)D_002B8F32, 1);
#endif
    if (Main_Init() == 0) {
#ifdef DOTR_DREAMCAST
        return 1;
#else
        return 0;
#endif
    }
#if defined(DOTR_DREAMCAST) && defined(DOTR_DC_SHARED_MEDIA_EXECUTOR)
    const int media_error = dotr_start_game_media();
    if (media_error == 0)
        Main_Loop();
    return dotr_media_finish_game(media_error, Main_Term);
#else
    Main_Loop();
    Main_Term();
    return 0;
#endif
}

/* Starts the hardware and every system: memory, files, pads, sound, renderer, models, text, the game. */
s32 Main_Init(void) {
#ifdef DOTR_DREAMCAST
    SzFile_Init();
#ifdef DOTR_SECTL_AFS
    if (!dotr_sectl_mount()) return 0;
#endif
#ifdef DOTR_DATA_AFS
    if (dotr_data_afs_mount() < 0) return 0;
#endif
#ifdef DOTR_DCO_SHARED_WINDOW
    if (dotr_shared_effect_mount() < 0) return 0;
#endif
    if(!dotr_native_game_open()) return 0;
    SzText_Init();
    SzPad_Init();
#else
    SzFile_Init();
    if (RhBase_Init(0, 0xA, 0x31, 0x600000, 0x780000, 0x180000, 0x4000000) == 0) {
        return 0;
    }
    RhBase_SetClearColorEx(0, 0, 0, 0);
    SzGame_ClearGsMem(0xA, 0, 0, 0, 0x400, 0x400);
    SzText_Init();
    SzPad_Init();
#endif
    SzSound_Init();
#ifdef DOTR_DREAMCAST
    if(!dotr_sound_boot_bank()) return 0;
#endif
    SzModel_Init();
    SzView_Init();
    SzFade_Init();
    SzGame_Init();
    SzEffect_Init();
    SzDebug_Init();
    SzPad_SetParam(0, 0xC, 1);
    SzPad_SetParam(1, 0xC, 1);
    if (SzView_Create(0) == 0) {
        return 0;
    }
    SzMsg_Initialize();
    SzData_Initialize();
    SzDuel_Initialize();
    SzBattle_Initialize();
    if (lMain_InitModel2() == 0) {
        return 0;
    }
    SzGame_SetMode(0x24, 0);
    SzFade_Entry(1, 0, 1, 0, 0x5A, 0);
    SzFade_SetKillFlag(1);
    SzFade_SetPauseFlag(1, 1);
    lMain_LoadModel();
    return 1;
}

typedef struct {
    s32 type;
    s32 data;
    s32 arg1;
    s32 arg2;
    u8 position[0x10];
    u8 rotation[0x10];
} Entry_00100350;

extern Entry_00100350 gMain_ModelData[];

/* Starts the model and effect systems. */
s32 lMain_InitModel2(void) {
    s32 index;

    index = 0;
    do {
        if (SzModel_Create(index) == 0) {
            return 0;
        }
        SzModel_SetPos(index, gMain_ModelData[index].position);
        SzModel_SetRot(index, gMain_ModelData[index].rotation);
        SzModel_Preset(index, gMain_ModelData[index].type, gMain_ModelData[index].data);
        if (gMain_ModelData[index].type == 5) {
            SzDuel_AddUnit(index - 0x1E, gMain_ModelData[index].arg1, gMain_ModelData[index].arg2,
                         SzDuel_Xax2New(gMain_ModelData[index].data), 1);
            SzDuel_SetUnitStatus(-1, index, 4, 1);
            SzDuel_SetUnitOpenRate(-1, index, 0, 0xFF);
            SzDuel_SetUnitCtlRateM(-1, index, 1, 0);
        } else if (gMain_ModelData[index].type == 4) {
            s32 mode;
            s32 handle;

            mode = (index - 0x14 < 5) ? 0 : 1;
            handle = SzDuel_Xax2New(gMain_ModelData[index].data);
            SzDuel_AddUnit(mode, gMain_ModelData[index].arg1, gMain_ModelData[index].arg2, handle, 0);
            SzDuel_SetUnitStatus(-1, index, 4, 1);
            SzDuel_SetUnitOpenRate(-1, index, 0, 0xFF);
            SzDuel_SetUnitCtlRateM(-1, index, 1, 0);
        }
        index++;
    } while (index < 0x54);
    return 1;
}

/* Shuts the systems down. */
#ifdef DOTR_DREAMCAST
s32 Main_Term(void) {
#else
void Main_Term(void) {
#endif
    s32 i;

#ifdef DOTR_DREAMCAST
    enum { TERM_READY, TERM_COMPLETE, TERM_DRAINING };
    static s32 phase;

    if (phase < 0 || phase == TERM_COMPLETE) {
        return phase;
    }
    if (phase == TERM_READY) {
        RhBase_SetVSyncCallback(NULL);
        phase = TERM_DRAINING;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
        game_media_closing = true;
#endif
    }
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if (game_media) {
        const int drained = dotr_drain_game_media();
        if (drained <= 0) {
            if (drained < 0)
                phase = drained;
            return drained;
        }
        /* The pinned carrier join can fail without setting errno. */
        errno = 0;
        if (dotr_media_executor_destroy(game_media) < 0) {
            if (errno == EBUSY) {
                return 0;
            }
            phase = errno ? -errno : -EIO;
            return phase;
        }
        game_media = NULL;
    }
#endif
    /* The native renderer returns only after its file, VMU and display
     * owners retire. Keep CPU model and view backing through that drain. */
    s32 status = RhBase_Term();
    if (status <= 0) {
        if (status < 0) {
            phase = status;
        }
        return status;
    }
#endif

    SzView_Destroy(0);
    i = 0;
    do {
        SzModel_Destroy(i);
        i += 1;
    } while (i < 0x54);
#ifndef DOTR_DREAMCAST
    RhBase_Term();
#endif
    SzPad_Term();
#ifdef DOTR_DREAMCAST
#ifdef DOTR_DATA_AFS
    dotr_asset_shutdown();
#endif
    phase = TERM_COMPLETE;
    return 1;
#endif
}

#ifdef DOTR_DREAMCAST
static bool loading_draw_pending;
static bool title_draw_pending;
static dotr_title_state_t held_title;
static void record_title(const dotr_title_state_t *title);
static int pending_world_mode = -1;
static void record_world(int mode);
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
static bool campaign_draw_pending;
#endif
#endif

/* The main loop: one game frame per pass. */
void Main_Loop(void) {
    RhBase_SetVSyncCallback(SzEffect_StoneProc);
    for (;;) {
        if (SzGame_GetMode(1) == 1
#ifdef DOTR_DREAMCAST
            && !loading_draw_pending
            && pending_world_mode < 0
#endif
        ) {
            lMain_LoadModel();
        }
        Main_LoopProc();
    }
}

#if defined(DOTR_DCO_SHARED_WINDOW) && defined(DOTR_DC_SHARED_MEDIA_EXECUTOR)
#include "dreamcast/sfx_device.h"
#include "dreamcast/pad.h"

/* Run only at a committed frame boundary. Never dispatch a PS2 debug
 * mode over a live scene. Use the original menu value slots and sound
 * commands (22/24), but only the already-owned SYSTEM bank. */
static void debug_menu(int mode) {
    static int step, row;
    if(!dotr_pad_take_debug() && !step) return;
    step = 0;
    int bgm = SzGame_GetMenuNum(22), sound = SzGame_GetMenuNum(24);
    if(!dotr_bgm_has_cue(bgm)) bgm = 2;
    int count = dotr_debug_system_cues();
    if((unsigned)sound >= (unsigned)count) sound = 0;
    unsigned previous = 0;
    int armed = 0, dirty = 1, exiting = 0;
    for(;;) {
        if(dirty) {
            int value = row >= 2 ? SzGame_GetMenuNum(26 + row) : row ? sound : bgm;
            if(!dotr_debug_panel(mode, SzGame_GetFrameCount(),
                    mode == 1 ? duelState.s.step : -1, row, value)) break;
        }
        dirty = 0;
        dotr_native_loading_idle_wait();
        SzSound_VSync();
        SzFile_DoRequest();
        struct dotr_pad_sample pad;
        if(!dotr_pad_sample(0, &pad)) { step = 0; break; }
        const unsigned keys = pad.buttons;
        if(exiting) {
            if(!keys) break;
            continue;
        }
        if(!keys) armed = 1;
        unsigned pressed = armed ? keys & ~previous : 0;
        previous = keys;
        if(!pressed) continue;
        if(pressed & (DOTR_KEY_B | DOTR_KEY_X)) {
            step = !!(pressed & DOTR_KEY_X);
            exiting = 1;
            continue;
        }
        if(pressed & DOTR_KEY_UP) row = (row + 4) % 5;
        else if(pressed & DOTR_KEY_DOWN) row = (row + 1) % 5;
        if(pressed & (DOTR_KEY_LEFT | DOTR_KEY_RIGHT)) {
            int delta = pressed & DOTR_KEY_RIGHT ? 1 : -1;
            if(row >= 2) {
                /* Original menu items 28,29: side masks. 30: concealment. */
                const int item = 26 + row;
                const int mask = row == 4 ? 1 : 3;
                SzGame_SetMenuNum(item, (SzGame_GetMenuNum(item) + delta) & mask);
            } else if(row == 1) {
                if(count) sound = (sound + delta + count) % count;
                SzGame_SetMenuNum(24, sound);
            } else {
                /* Track IDs are sparse; skip absent ACX rows. */
                int next = bgm;
                do next = (next + delta + 10000) % 10000;
                while(next != bgm && !dotr_bgm_has_cue(next));
                bgm = next;
                SzGame_SetMenuNum(22, bgm);
            }
        }
        if(pressed & DOTR_KEY_Y) SzSound_StopBGM(0x100);
        else if(pressed & DOTR_KEY_A) {
            if(row == 1) { if(count) SzSound_PlaySE(0, sound); }
            else if(!row && dotr_bgm_has_cue(bgm)) SzSound_PlayBGM(bgm, 1);
        }
        dirty = 1;
    }
    dotr_debug_panel_close();
}
#endif

/* One game frame: pads, the current game mode, drawing, and waiting for the frame's vertical blanks. */
void Main_LoopProc(void) {
#ifdef DOTR_DREAMCAST
    if (title_draw_pending) {
        SzSound_VSync();
        SzFile_DoRequest();
        record_title(&held_title);
        goto after_draw;
    }
    /* The draw already owns the camera, requests and effect scope. Resume
     * only preparation: no second pad, gameplay, fade or animation tick. */
    if (pending_world_mode >= 0) {
        record_world(pending_world_mode);
        goto after_draw;
    }
#endif
    SzPad_Status();
    SzSound_VSync();
    SzFile_DoRequest();
#ifdef DOTR_DREAMCAST
    if (!loading_draw_pending
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
        && !campaign_draw_pending
#endif
    ) {
        dotr_rule_cards_begin_tick();
        SzGame_ModeAct();
    }
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    /* These interludes do not change modes. Keep servicing sound and
     * files once per pass while the previous scanout remains visible. */
    const int campaign_status = dotr_game_campaign_step();
    if(campaign_status == -EAGAIN) {
        campaign_draw_pending = true;
        dotr_native_loading_idle_wait();
        return;
    }
    if(campaign_status) {
        errno = campaign_status < 0 ? -campaign_status : EIO;
        dotr_native_unsupported(dotr_map_departing() ? "first campaign map readiness" :
                                                        "campaign field replacement");
    }
    campaign_draw_pending = false;
#endif
    dotr_loading_layer_t loading;
    const bool needs_atlas = loading_draw_pending ||
        (dotr_game_cold_loading(&loading) > 0 && loading.draw_atlas);
    const int atlas_status = dotr_loading_atlas_service(needs_atlas || SzGame_GetMode(1) == 10);
    if (needs_atlas && atlas_status == -EAGAIN) {
        /* Keep the last completed scanout and hold this draw. The next
         * outer pass services the normal audio and file owners once. */
        loading_draw_pending = true;
        dotr_native_loading_idle_wait();
        return;
    }
    if (needs_atlas && atlas_status < 0)
        dotr_native_unsupported("loading atlas");
    loading_draw_pending = false;
#else
    SzGame_ModeAct();
#endif
    SzView_DoRequest(-1, -1);
    SzDuel_DoUnitRequest();
    Main_Draw();
#ifdef DOTR_DREAMCAST
after_draw:
    if (title_draw_pending || pending_world_mode >= 0)
        return;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    dotr_bgm_refill_due(g_SDValue);
#endif
    SzGame_SetFrameSpeed(dotr_native_game_flip());
#else
    SzGame_SetFrameSpeed(RhBase_FlipBuffer());
#endif
    if (SzGame_GetStabilizer() != 0) {
        SzGame_SetFrameSpeed(1);
    } else {
        SzGame_SetStabilizer(1);
    }
#ifdef DOTR_DREAMCAST
    /* Select after mode dispatch, before sampling for the next game tick.
     * Neither the interrupt path nor the movie player reads duel state. */
    const int pad_mode = SzGame_GetMode(1);
    for(unsigned port=0; port<2; ++port) {
        int state = pad_mode==8 ? duelState.s.pstate[port] :
                    pad_mode==6 ? duelState.s.mode : -1;
        dotr_pad_context_t context = dotr_gallery_context(pad_mode,port,state);
        if(pad_mode==1 && duelState.s.turnOwner<2)
            context = dotr_board_context(port,duelState.s.players[duelState.s.turnOwner].duelistId,
                                         duelState.s.step);
        dotr_pad_select_context(port,context);
    }
#endif
    Main_VSync();
    SzGame_AddFrameCount();
#if defined(DOTR_DCO_SHARED_WINDOW) && defined(DOTR_DC_SHARED_MEDIA_EXECUTOR)
    debug_menu(pad_mode);
#endif
    SzPad_Act();
}

/* Both display circuits select the same buffer one scanline apart; dim selects their blend. */
void func_00100610(s32 dim) {
#ifdef DOTR_DREAMCAST
    (void)dim;
    if(dotr_native_present((unsigned)frameBufferIndex & 1)<0)
        dotr_native_unsupported("scanout");
#else
    s32 width;
    s32 height;
    s32 fbp;
    s32 psm;

    RhBase_GetScreenSize(&width, &height);
    RhBase_GetBufferFormatEx(0, &fbp, &psm, NULL);
    *(s64 *)GS_PMODE_ADDR = ((s64) (dim ? 0x7F : 0xFF) << 8) | 0x23;
    *(s64 *)GS_DISPFB2_ADDR = ((s64) psm << 15) | ((s64) (fbp >> 5) | ((s64) (width >> 6) << 9));
    *(s64 *)GS_DISPLAY2_ADDR = ((s64) (height - 1) << 44) | (((s64) ((width * 4) - 1) << 32) | 0x0183227C);
    *(s64 *)GS_DISPFB1_ADDR = ((s64) psm << 15) | ((s64) (fbp >> 5) | ((s64) (width >> 6) << 9));
    *(s64 *)GS_DISPLAY1_ADDR = ((s64) (height - 1) << 44) | (((s64) ((width * 4) - 1) << 32) | 0x0183327C);
    *(s64 *)GS_EXTWRITE_ADDR = 0;
#endif
}

/* Loads the models every mode needs. */
void lMain_LoadModel(void) {
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_GetModelType(s32);
#endif
    s32 i;
    s32 type;

#ifdef DOTR_DREAMCAST
    for (i = dotr_szmodel_next_pending(0); i >= 0; i = dotr_szmodel_next_pending(i + 1)) {
        type = SzModel_GetModelType(i);
#else
    for (i = 0; i < 0x54; i++) {
        type = SzModel_GetModelType(i);
        if (SzModel_IsModelReady(i) == 0) {
            continue;
        }
#endif
        if (type == 4 || type == 5) {
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_PRACTICE_ACTORS)
            const Unit *unit = (const Unit *)SzDuel_GetUnit(-1, i);
            if (!unit || (type == 4 && !dotr_szmodel_board_wanted(i, unit)))
                continue;
#else
            if (SzDuel_GetUnit(-1, i) == 0) {
                continue;
            }
#endif
        }
        SzModel_Load(i, -1, -1, 1);
    }
}

/* The main program's vertical-blank handler. */
s32 Main_VSync(void) {
    func_0019A5C8();
    SzPad_VSync();
    SzGame_VSync();
    return 0;
}

typedef union {
    f32 value;
    struct {
        u8 r, g, b, a;
    } color;
} Color_00100850;

/* Draws a frame: the 3D scene, the overlays, soft focus, then swaps the buffers. */
#ifdef DOTR_DREAMCAST
/* Keep the authored title tick and its effect scope while the regular
 * file pump completes the rose state. Never spin inside presentation. */
static void record_title(const dotr_title_state_t *title) {
    int status = dotr_native_title_record(title);
    if (status < 0) dotr_native_unsupported("title layers");
    if (status > 0) {
        if (!title_draw_pending) held_title = *title;
        title_draw_pending = true;
        dotr_native_loading_idle_wait();
        return;
    }
    title_draw_pending = false;
    dotr_mode_fade_sync(dotr_game_refresh_count());
    SzFade_DispAll();
#ifdef DOTR_DCO_SHARED_WINDOW
    dotr_shared_effect_draw_scope(0);
#endif
}

static void record_world(int mode) {
    int status = dotr_native_world_record(mode);
    if (status < 0)
        dotr_native_unsupported("native world frame");
    pending_world_mode = status ? mode : -1;
    if (status)
        return;
    dotr_mode_fade_sync(dotr_game_refresh_count());
    SzFade_DispAll();
#ifdef DOTR_DCO_SHARED_WINDOW
    dotr_shared_effect_draw_scope(0);
#endif
}
#endif

void Main_Draw(void) {
#ifdef DOTR_DREAMCAST
#ifdef DOTR_DCO_SHARED_WINDOW
    dotr_shared_effect_draw_scope(1);
#endif
    dotr_card_popups_t popups={0};
    dotr_title_state_t title={0};
    int mode = SzGame_GetMode(1);
    int title_mode = mode == 10;
    dotr_loading_layer_t loading;
    dotr_game_loading_sync(dotr_game_refresh_count());
    int loading_mode = dotr_game_cold_loading(&loading);
#ifdef DOTR_DC_VMU_FILE_PICKER
    dotr_vmu_layer_t vmu;
    int vmu_mode = loading_mode ? 0 : dotr_game_vmu_layer(&vmu);
#else
    const int vmu_mode = 0;
#endif
    int world_mode = !loading_mode && !vmu_mode && !title_mode && mode != 36 &&
        dotr_native_world_accepts(mode);
    int active = loading_mode ? loading_mode : (vmu_mode ? vmu_mode : world_mode);
    if (!active)
        active = title_mode ? dotr_game_title_snapshot(&title) : dotr_game_boot_dialogs(&popups);
#ifdef DOTR_DREAMCAST_CAMPAIGN_OPENING
    const bool opening_capture = mode == 11 && world_mode;
#else
    const bool opening_capture = false;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
    const bool practice_capture = mode == 1 && world_mode;
#else
    const bool practice_capture = false;
#endif
    /* The installed mode-1 producer snapshots this level in its frame bank. */
    const bool practice_blur = mode == 1 && world_mode;
    if(active < 0 || (!vmu_mode && ((SzGame_InqAutoBlur() && !practice_blur) ||
                                    (SzEffect_IsUse2(-1,-1) && !opening_capture && !practice_capture))))
        dotr_native_unsupported("mode, effect or blur");
    /* Custom Duel and Trade use the original paired-save jobs, not
     * Continue's file picker. Give their card messages the same modal
     * bank as boot, including the authored selection and offsets. */
    if(title_mode && active && !vmu_mode && dotr_game_card_popups(&popups)<0)
        dotr_native_unsupported("title dialog format");
    /* A loading frame owns presentation while incoming model flags are set. */
    if(!loading_mode && !title_mode && !world_mode && !vmu_mode) {
        for(int slot=0;slot<84;slot++)
            if(SzModel_GetDrawFlag(slot))
                dotr_native_unsupported("model");
    }
    dotr_szmodel_clear_order_hints();
    if(world_mode && dotr_native_world_before_view(mode) != 0)
        dotr_native_unsupported("native world camera");
    int view_status = dotr_apply_game_view(0);
    dotr_text_finish_effect_requests();
    if (loading_mode) {
        if (dotr_native_loading_record(&loading) < 0)
            dotr_native_unsupported("loading bank");
#ifdef DOTR_DC_VMU_FILE_PICKER
    } else if (vmu_mode) {
        if(dotr_native_vmu_record(&vmu, SzGame_GetFrameCount()) < 0)
            dotr_native_unsupported("VMU menu bank");
#endif
    } else if (world_mode) {
        if (view_status <= 0)
            dotr_native_unsupported("native world frame");
        record_world(mode);
        return;
    } else if(title_mode && active && !popups.count) {
        record_title(&title);
        return;
    } else if(dotr_native_boot_record(&popups, SzGame_GetFrameCount())<0) {
        dotr_native_unsupported("boot dialog layers");
    }
    /* The incoming reveal runs after the pending mode has committed. */
    if(!loading_mode && !vmu_mode && title_mode)
        dotr_mode_fade_sync(dotr_game_refresh_count());
    SzFade_DispAll();
    if (loading_mode && loading.draw_atlas) dotr_game_loading_advance();
#ifdef DOTR_DCO_SHARED_WINDOW
    dotr_shared_effect_draw_scope(0);
#endif
#else
    extern s32 SzGame_InqAutoBlur();
    extern s32 SzText_InitClutManage();
    extern s32 ExDitherMode_Pipe();
    extern s32 ExGetAlphaVal();
    extern Color_00100850 D_0028B840;
    Color_00100850 color;
    s32 initial;
    s32 allocation;
    s32 i;
    s32 level;

    initial = RhBase_GetVifPacketArea();
    SzText_InitClutManage(0, 0);
    SzModel_SetDrawCache(0);
    RhBase_SetVifPacketArea(RhZSort_Finish_Pipe(SzDuel_DrawStage_Pipe(SzBattle_DrawStage_Pipe(SzView_Set_Pipe(ExDitherMatrixEz_Pipe(ExDitherMode_Pipe(RhBase_SetZBufferMode(initial, 1), 1), 1), 0)))));
    ExDitherMatrixEz(2);
    SzGame_ModeDraw();
    SzModel_SetDrawCache(0);
    ExZBufferMode(0);
    ExDitherMatrixEz(3);
    if (SzEffect_IsUse2(0, -1) == 0) {
        if ((SzEffect_IsUse2(1, -1) == 0) && (SzEffect_IsUse2(2, -1) == 0)) {
            SzText_FreeRequest(4, -1);
        }
    }
    if (SzEffect_IsUse2(0, -1) == 0) {
        if (SzEffect_IsUse2(1, -1) == 0) {
            SzText_FreeRequest(5, -1);
            SzText_FreeRequest(8, -1);
        }
    }
    if (SzEffect_IsUse2(1, -1) == 0) {
        if (SzEffect_IsUse2(2, -1) == 0) {
            SzText_FreeRequest(6, -1);
        }
    }
    allocation = 0x3BC0;
    allocation += SzText_InitClutManage(allocation, 2);
    allocation += SzText_DoRequest(4, allocation);
    allocation += SzText_DoRequest(5, allocation);
    allocation += SzText_DoRequest(6, allocation);
    SzText_DoRequest(8, allocation);
    ExFlushTexture();
    ExInitPrim();
    SzDuel_DrawStageAfter();
    SzModel_DrawMotionBlur(-1);
    SzDuel_DrawUnit();
    i = 0;
    do {
        SzModel_SetMaxOT(i, 0);
        i += 1;
    } while (i < 0x54);
    SzEffect_Draw(0);
    SzEffect_Draw(1);
    SzEffect_Draw(2);
    SzDuel_DrawAllCard();
    ExTermPrim();
    ExZBufferMode(1);
    SzGame_ModeDrawAfter();
    ExDitherMatrixEz(2);
    if ((level = SzGame_InqAutoBlur()) > 0) {
        s64 image = ExGetAlphaVal(0);
        color = D_0028B840;
        color.color.a = level << 4;
        ExSortDispBlur(0, 0, 1, image, (s32)&color);
    }
    SzFade_DispAll();
    ExDitherMatrixEz(3);
    SzGame_ModeDrawLast();
#endif
}
