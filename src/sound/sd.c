/* Dreamcast sound (SD_*): start-up, BGM and sound-effect calls. */

#include "common.h"
#include "dreamcast/sound_work.h"
#include "group_queue_dc.h"
#include "dreamcast/sfx_device.h"
#define SD_OUTPUT_TYPE (dotr_sound_state(g_SDValue)->output_type)
#include "dreamcast/bgm.h"
static void check_ambience_requests(void);

void SD_InitializeDevice(void) {
    dotr_sound_state_t *state = dotr_sound_state(g_SDValue);
    if (!state || !g_SDBuffer) return;
    if (!(state->flags & 1)) {
        if (!dotr_sound_device_init()) return;
        dotr_bgm_suspend(0);
        /* Publish readiness only after stream initialization. */
        state->flags |= 0x71;
        state->services |= 0xE;
        state->output_type = 0;
    }
    state->flags |= 0x80;
}

/* Bind the game control block before publishing device readiness. */
s32 SD_Init(s32 work) {
    g_SDValue = (s32 *)work;
    g_SDBuffer = work + DOTR_SD_CONTROL_BYTES;
    func_00198948(g_SDValue, 0, DOTR_SD_CONTROL_BYTES);
    dotr_sound_state_t *state = dotr_sound_state(g_SDValue);
    state->current = state->next = state->playing_id = -1;
    SD_ClearXferQueue();
    SD_InitializeDevice();
    return !!(g_SDValue[0]&1);
}

/* Shut down the sound driver. */
void SD_Term(void) {
    if(!dotr_bgm_stop_cue()) return;
}

/* Pauses (`suspend` 1) or resumes the sound system, muting the music while paused. */
void SD_SuspendSoundSystem(s32 suspend) {
#ifdef DOTR_SOUND_EFFECTS_ONLY
    (void)suspend; /* Suspension only controls BGM gains. */
#else
    if (suspend != 0) {
        SD_BGMSetSourceLevel(0, 0);
        dotr_bgm_fade(0x7fff,1);
    }
    /* Retail F006 gates the VBlank gain handler, not the SPU, file
       queue or sequencer. The native gain handler owns the same latch. */
    dotr_bgm_suspend(suspend);
#endif
}

/* The sound driver's per-frame work: bank transfers and ADX service. */
void SD_CallEveryVSync(void) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    if (g_SDValue[0] & 1) {
#ifndef DOTR_SOUND_EFFECTS_ONLY
        dotr_bgm_watch(g_SDValue);
#endif
        dotr_sfx_service_groups();
        dotr_sfx_watch();
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
        dotr_sfx_cloud_tick();
#endif
        check_ambience_requests();
    }
}

/* Preloads music `bgm` (`mode`) so it can start without a wait. */
s32 SD_BGMPreLoad(s32 bgm, s32 mode) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return 0;
    }
    return dotr_bgm_request_cue(bgm, mode ? DOTR_BGM_PLAY : DOTR_BGM_PREPARE);
}

/* Whether the sound driver is still reading from the disc. */
s32 SD_IsLoadingNow(void) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return 0;
    }
    return (*g_SDValue & 0x2000) ? 1 : 0;
}

/* Sets the sound output (`type`: stereo or mono). */
void SD_SetOutputType(s32 type) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    /* F003 changes the voice pan policy; it does not remix AutoDMA music.
       The native effect admission paths consume this field directly. */
    dotr_sound_state(g_SDValue)->output_type = type;
}

/* Stops the music and every sound effect. */
void SD_StopAll(void) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    SD_BGMStop();
    SD_SEStopAll();
}

/* Stops the streamed music. */
void SD_BGMStop(void) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    if (g_SDValue[1] & 2) {
        if (g_SDValue[0] & 1) {
            if (!dotr_bgm_stop_cue()) return;
        }
        g_SDValue[0] &= ~0x200;
    }
}

/* The argument is the raw gain decrement per eligible VBlank. */
void SD_BGMFadeOut(s16 frames) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    if (g_SDValue[1] & 2) {
        dotr_bgm_fade(frames,0);
    }
}

/* The sound driver's first status word (0 before it is set up). */
static inline u32 flags_0010A0F0(void) {
    if (g_SDValue == NULL) {
        return 0;
    }
    return *(u32 *)g_SDValue;
}

/* The music's current volume. */
s32 SD_BGMGetVolume(void) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return 0;
    }
    if ((u64)flags_0010A0F0() & 0x100) {
        return dotr_sound_state(g_SDValue)->gain;
    }
    return 0;
}

/* Sets the music's level (`level`) for channel `channel`. */
void SD_BGMSetSourceLevel(s32 channel, s32 level) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    if ((g_SDValue[1] & 2) && (g_SDValue[0] & 1)) {
        dotr_bgm_source_level(channel,level);
    }
}

/* Submit the first and second cue IDs to the ordinary banked voice allocator. */
void SD_SEPlay2(s32 slot, s32 se, s32 second_cue) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    if ((g_SDValue[1] & 4) && (g_SDValue[0] & 1) && ((s64)SD_iGetSDStatus() & 0x80)) {
        dotr_sfx_play(slot,(u8)se,(u8)second_cue,0,0,0,0,SD_OUTPUT_TYPE);
    }
}

/* The send selector controls reverb routing; pitch comes from the cue's note/fine. */
void SD_SEPlayWithParam6(s32 slot, s32 se, s32 volume, s32 pan, s32 send, s32 flags) {

    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    if ((g_SDValue[1] & 4) && (g_SDValue[0] & 1) && ((s64)SD_iGetSDStatus() & 0x80)) {
        dotr_sfx_play((u8)slot,(u8)se,(u8)se,volume?128u|(volume&127):0,pan&127,(u8)send,(u8)flags,SD_OUTPUT_TYPE);
    }
}

/* Use the cue defaults. Nonzero control suppresses a duplicate bank/cue. */
void SD_SEPlayOnlyOnce(s32 slot, s32 se, s32 flags) {
    SD_SEPlayWithParam6(slot, se, 0, 0, 0, flags);
}

/* Stops sound effect `se` of the group loaded in slot `slot`. */
void SD_SEStop(s32 slot, s32 se) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    if ((g_SDValue[1] & 4) && (g_SDValue[0] & 1) && ((s64)SD_iGetSDStatus() & 0x80)) {
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
        if(slot==0 && se<0) dotr_sfx_cloud_quiesce();
#endif
        if((unsigned)slot<4) dotr_sfx_stop(slot,se);
    }
}

/* Stops every sound effect. */
void SD_SEStopAll(void) {
    if (g_SDValue == NULL || g_SDBuffer == 0) {
        return;
    }
    if ((g_SDValue[1] & 4) && (g_SDValue[0] & 1) && ((s64)SD_iGetSDStatus() & 0x80)) {
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
        dotr_sfx_cloud_quiesce();
#endif
        dotr_sfx_stop(-1,-1);
    }
}

/* No ENV streams ship with this data set. Retain the two game requests
 * and the movie-aware file probe, without
 * reporting that an unsupported descriptor started playing. */
static void check_ambience_requests(void) {
    dotr_sound_state_t *state = dotr_sound_state(g_SDValue);
    if (!state || !(state->services & 8)) return;
    for (unsigned i = 0; i < 2; ++i) {
        if (state->ambience_state[i] != 1) {
            state->ambience_state[i] = 0;
            continue;
        }
        if (state->ambience_busy || state->ambience_pending) return;
        unsigned id = state->ambience_id[i];
        state->ambience_state[i] = 0;
        if (id > 99999) continue;
        char name[] = "env00000.env";
        for (int j = 7; j >= 3; --j, id /= 10) name[j] = '0' + id % 10;
        if (RhFile_ExistFile((s32)name)) {
            extern int printf(const char *, ...);
            printf("DotR: unsupported ambience asset %s\n", name);
            return;
        }
    }
    if (!(state->flags & 0x200000)) state->flags &= ~0x8000;
}
