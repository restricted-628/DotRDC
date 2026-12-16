/* The game's sound calls (SzSound_*). */

#include "common.h"
#ifdef DOTR_DC_ADX_BGM
#include "dreamcast/bgm.h"
#endif
#ifdef DOTR_DC_SFX_BANKS
#include "dreamcast/sfx_device.h"
#include "group_queue_dc.h"
#endif
#ifdef DOTR_DREAMCAST
#include <errno.h>
#include "dreamcast/file_disc.h"
#include "dreamcast/sound_transition.h"
static int movie_sound_held;
/* Native status and transfer workspace; not a fixed EE address. */
extern u8 dotr_sd_work[];
#endif

typedef struct State_00217410 {
    s16 slots[4];
    s8 enabled : 1;
    s8 reserved : 7;
    u8 padding[3];
} State_00217410;

extern State_00217410 soundState; /* original: gSzSound_sl */
extern u8 D_002D0930[];
#ifdef DOTR_DC_SFX_BANKS
void dotr_sfx_group_failed(s32 slot) { soundState.slots[slot]=-1; }
#endif

/* Starts the sound system: the IOP driver, the sound effect groups, the music. */
void SzSound_Init(void) {
#ifndef DOTR_DREAMCAST
    extern u8 *getenv();
#endif
    State_00217410 *state = &soundState;
    s16 *slot;
    s32 i;

#ifdef DOTR_DC_SFX_BANKS
    if(state->enabled) return; /* preserve pending disc/DMA owners */
#endif
    RhMem_FillMemory((s8 *)&soundState, 0, 0xC);
#ifdef DOTR_DC_ADX_BGM
    state->enabled = 1; /* Native media use named /cd inputs, not the SDDIR switch. */
#elif defined(DOTR_DREAMCAST)
    state->enabled = dotr_disc_env((const char *)D_002D0930) ? 1 : 0;
#else
    state->enabled = getenv(D_002D0930) ? 1 : 0;
#endif
    if (state->enabled) {
#ifdef DOTR_DREAMCAST
        if(!SD_Init((s32)dotr_sd_work)) { state->enabled=0; return; }
#else
        SD_Init(0x400000);
#endif
        SD_BGMSetSourceLevel(0x80, 0x80);
        slot = state->slots;
        i = 0;
        do {
            i += 1;
            *slot++ = -1;
        } while (i < 4);
        SzSound_SetOutput(1);
    }
}

#ifdef DOTR_DREAMCAST
/* Only called at the initial Main_Init barrier, never on mode re-entry.
 * The ordinary queue still owns the game's subsequent group selection. */
int dotr_sound_boot_bank(void) {
#ifdef DOTR_DC_SFX_BANKS
    extern void thd_sleep(unsigned ms);
#ifdef DOTR_DC_ADX_BGM
    /* Native music + banks are required. A failed SD_Init must not
       look like an intentionally disabled sound driver at Main_Init. */
    if(!soundState.enabled) return 0;
#endif
    if(soundState.enabled) {
        if(!dotr_sfx_device_begin_boot()) return 0;
        int status;
        while(!(status=dotr_sfx_device_poll())) thd_sleep(1);
        return status>0;
    }
#endif
    return 1;
}
#endif

typedef struct Flags_002174D0 {
    s8 active : 1;
} Flags_002174D0;

typedef struct State_002174D0 {
    u8 pad[8];
    Flags_002174D0 flags;
} State_002174D0;

struct State_00217410;

/* Ends the sound system. */
void SzSound_Term(void) {
    extern struct State_00217410 soundState;
    extern Flags_002174D0 soundOutRelated;
    State_002174D0 *state = (State_002174D0 *)&soundState;

    if (soundOutRelated.active) {
#ifdef DOTR_DC_SFX_BANKS
        if(sound_groups_pending()) return;
#endif
#ifdef DOTR_DC_ADX_BGM
        if(!dotr_bgm_stop_cue()) return; /* keep ownership on failed stop */
#endif
#ifdef DOTR_DC_SFX_BANKS
#ifdef DOTR_DC_SFX_RING_WORKER
        if(dotr_sfx_quiesce()<0) return;
        if(dotr_stage_hold_prefill(1)<0) {
            dotr_stage_hold_prefill(0);
            return;
        }
#endif
        if(!dotr_sfx_device_clear()) {
#ifdef DOTR_DC_SFX_RING_WORKER
            dotr_stage_hold_prefill(0);
#endif
            return;
        }
#endif
        SD_Term();
        state->flags.active = 0;
    }
}

#ifdef DOTR_DREAMCAST
typedef Flags_002174D0 Flags_00217530;
#else
typedef struct {
    s8 active : 1;
} Flags_00217530;
#endif

extern Flags_00217530 soundOutRelated;

/* Whether the sound system is ready. */
s32 SzSound_IsStandby(void) {
    return soundOutRelated.active != 0 ? 1 : 0;
}

#ifndef GAME_H
/* The game translation unit already declares this global with its local type. */
typedef struct {
    signed char active : 1;
} Flags_00217530;

extern Flags_00217530 soundOutRelated;
#endif

#ifdef DOTR_DREAMCAST
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
int dotr_sound_cloud_pair(void) {
    if(movie_sound_held || sound_groups_pending()) {
        errno=EAGAIN;
        return 0;
    }
    if(!soundOutRelated.active) {
        errno=ENODEV;
        return -1;
    }
    if(soundState.slots[0]!=0 || ((s32)SD_iGetSDStatus() & 0x4000)) {
        errno=EAGAIN;
        return 0;
    }
#ifdef DOTR_DC_AUDIO_PHASE_TRACE
    int result=dotr_sfx_cloud_start();
    if(result)
        dotr_audio_phase_sample(result>0 ? DOTR_AUDIO_CLOUD_ADMITTED : DOTR_AUDIO_CLOUD_FAILED,
                                -1, 0);
    return result;
#else
    return dotr_sfx_cloud_start();
#endif
}
#endif

int dotr_sound_movie_enter(void) {
    dotr_audio_phase_sample(DOTR_AUDIO_MOVIE_REQUEST, -1, 0);
    if(movie_sound_held) {
        errno=EBUSY;
        return -1;
    }
#if defined(DOTR_DC_SFX_BANKS) && defined(DOTR_DC_SFX_VOICES)
    /* Queued bank loads remain parked while the movie owns sound service.
     * Only an admitted transfer can still own an AICA or disc buffer. */
    if(dotr_sfx_device_busy()) {
        errno=EBUSY;
        return -1;
    }
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
    if(dotr_sfx_cloud_quiesce()<0) return -1;
#endif
    if(dotr_sfx_quiesce()<0) return -1;
#ifdef DOTR_DC_SFX_RING_WORKER
    if(dotr_stage_hold_prefill(1)<0) {
        int error=errno;
        dotr_stage_hold_prefill(0);
        errno=error;
        return -1;
    }
#endif
#endif
#ifdef DOTR_DC_ADX_BGM
    if(soundOutRelated.active) {
        /* Only the checked BGM owner may retire its callbacks and source. */
        errno=0;
        if(!dotr_bgm_stop_cue()) {
            int error=errno ? errno : EIO;
#if defined(DOTR_DC_SFX_BANKS) && defined(DOTR_DC_SFX_VOICES) && defined(DOTR_DC_SFX_RING_WORKER)
            dotr_stage_hold_prefill(0);
#endif
            errno=error;
            return -1;
        }
    }
    dotr_bgm_suspend(1);
#endif
    movie_sound_held=1;
    dotr_audio_phase_sample(DOTR_AUDIO_MOVIE_ADMITTED, -1, 0);
    return 0;
}

void dotr_sound_movie_leave(void) {
#if defined(DOTR_DC_SFX_BANKS) && defined(DOTR_DC_SFX_VOICES) && defined(DOTR_DC_SFX_RING_WORKER)
    if(movie_sound_held) dotr_stage_hold_prefill(0);
#endif
#ifdef DOTR_DC_ADX_BGM
    dotr_bgm_suspend(0);
#endif
    movie_sound_held=0;
    dotr_audio_phase_sample(DOTR_AUDIO_MOVIE_LEFT, -1, 0);
}
#endif

/* The sound system's per-vertical-blank work. */
void SzSound_VSync(void) {
#ifdef DOTR_DREAMCAST
    if(movie_sound_held) return;
#endif
    if (soundOutRelated.active) {
        SD_CallEveryVSync();
    }
}

/* Loads sound effect group `group` into channel `channel` (0..3), unless it is already there (`force` reloads). */
s32 SzSound_TransferSEGrp(s32 channel, s32 group, s32 force) {
#ifndef DOTR_DC_SFX_BANKS
    extern char *seGroupFileNames[];
#endif
#ifndef DOTR_DREAMCAST
    extern void func_0019B648();
    extern s32 SD_iTransferSEGrpToIop();
#endif
    State_00217410 *state = &soundState;
#ifndef DOTR_DC_SFX_BANKS
    char text[0x80];
#endif

    if (!soundOutRelated.active) {
        return 0;
    }
    if (channel < 0 || channel >= 4) {
        return 0;
    }
    if (force == 0 && state->slots[channel] == group) {
        return 1;
    }
#ifdef DOTR_DC_SFX_BANKS
    unsigned member=channel<2 ? 0 : (unsigned)SzDuel_Xax2New(group);
    if((channel<2 && group!=0) || member>=683) return 0;
    if(!force && !sound_groups_pending() &&
       dotr_sfx_device_reselect((unsigned)channel,group,member)) {
        state->slots[channel]=group;
        return 1;
    }
    SD_SEStop(channel, -1);
    if(!dotr_sfx_queue_group(channel,group,member)) return 0;
    state->slots[channel]=group;
    return 1;
#else
    state->slots[channel] = group;
    SD_SEStop(channel, -1);
    switch (channel) {
    case 0:
    case 1:
        func_0019B648(text, seGroupFileNames[channel], group);
        break;
    default:
        func_0019B648(text, seGroupFileNames[channel], group, group);
        break;
    }
    return SD_iTransferSEGrpToIop(channel, text);
#endif
}

#ifndef GAME_H
typedef struct {
    signed char active : 1;
} Flags_002176B0;
extern Flags_002176B0 soundOutRelated;
#endif

/* Whether a sound effect is playing. */
s32 SzSound_IsPlaySE(void) {
#ifndef DOTR_DREAMCAST
    extern s64 SD_iGetSDStatus();
#endif

    if (!soundOutRelated.active) {
        return 0;
    }
    return !((s32)SD_iGetSDStatus() & 0x4000) ? 1 : 0;
}

/* Bit 15 requests duplicate suppression. Sample loop markers are in the bank. */
s32 SzSound_PlaySE(s32 channel, s32 se) {
#ifndef DOTR_DREAMCAST
    extern s64 SD_iGetSDStatus();
#endif
    State_00217410 *state = &soundState;

    if (!soundOutRelated.active) {
        return 0;
    }
    if (channel < 0 || channel >= 4) {
        return 0;
    }
    if (state->slots[channel] < 0) {
        return 0;
    }
    if ((s32)SD_iGetSDStatus() & 0x4000) {
        return 0;
    }
#ifdef DOTR_DC_SFX_BANKS
    if(!dotr_sfx_device_ready(channel,state->slots[channel])) return 0;
#endif
    SD_SEPlayOnlyOnce(channel, se & 0x7FFF, (se & 0x8000) ? 1 : 0);
    return 1;
}

/* Supply two cue IDs in one bank. The second ID is not a pan value. */
s32 SzSound_StereoPlaySE(s32 channel, s32 se, s32 second_cue) {
#ifndef DOTR_DREAMCAST
    extern s64 SD_iGetSDStatus();
#endif
    State_00217410 *state = &soundState;

    if (!soundOutRelated.active) {
        return 0;
    }
    if (channel < 0 || channel >= 4) {
        return 0;
    }
    if (state->slots[channel] < 0) {
        return 0;
    }
    if ((s32) SD_iGetSDStatus() & 0x4000) {
        return 0;
    }
    se &= 0x7FFF;
    second_cue &= 0x7FFF;
#ifdef DOTR_DC_SFX_BANKS
    if(!dotr_sfx_device_ready(channel,state->slots[channel])) return 0;
#endif
    SD_SEPlay2(channel, se, second_cue);
    return 1;
}

/* Stops sound effect `se` (-1: all) of channel `channel`. */
s32 SzSound_StopSE(s32 channel, s32 se) {
    State_00217410 *state = &soundState;

    if (!soundOutRelated.active) {
        return 0;
    }
    if (channel < 0 || channel >= 4) {
        return 0;
    }
    if (state->slots[channel] < 0) {
        return 0;
    }
    if ((s64)SD_iGetSDStatus() & 0x4000) {
        return 0;
    }
    SD_SEStop(channel, se);
    return 1;
}

/* Starts music `bgm` (preloading it), with `mode`. */
s32 SzSound_PlayBGM(s32 bgm, s32 mode) {
    if (soundOutRelated.active == 0) {
        return 0;
    }
#ifdef DOTR_DC_ADX_BGM
    return SD_BGMPreLoad(bgm, mode);
#else
    SD_BGMPreLoad(bgm, mode);
    return 1;
#endif
}

/* Whether music is still loading. */
s32 SzSound_IsLoadingBGM(void) {
    if (soundOutRelated.active == 0) {
        return 0;
    }
    return (SD_IsLoadingNow() != 0) ? 1 : 0;
}

typedef struct {
    s8 enabled : 1;
} Flags_00217A10;

extern Flags_00217A10 D_0034F6E8_2;

/* Stops the music, fading it out over `fade` frames (0: at once). */
s32 SzSound_StopBGM(s64 fade) {
    if (D_0034F6E8_2.enabled == 0) {
        return 0;
    }
    if (fade > 0) {
        SD_BGMFadeOut((s16) fade);
    } else {
        SD_BGMStop();
    }
    return 1;
}

typedef struct {
    s8 active : 1;
    s8 mode : 1;
} Flags_00217A70;

typedef struct {
    u8 pad[8];
    Flags_00217A70 flags;
} State_00217A70;

extern State_00217A70 soundState_2; /* original: gSzSound_sl */

/* Sets the sound output: stereo (`stereo` set) or mono. */
s32 SzSound_SetOutput(s32 stereo) {
    State_00217A70 *state = &soundState_2;

    if (D_0034F6E8_2.enabled == 0) {
        return 0;
    }
    state->flags.mode = (s8)(stereo ? 1 : 0);
    SD_SetOutputType(state->flags.mode ? 0 : 1);
    return 1;
}
