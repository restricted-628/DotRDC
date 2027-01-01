/* Sound driver: ADX cue requests. */

#include "common.h"
#include "dreamcast/bgm.h"
#include "dreamcast/sound_state.h"

/* The sound driver's status word. */
s32 SD_iGetSDStatus(void) {
    return *g_SDValue;
}

/* This small mailbox is shared with kos_bgm.c. These are game-visible
 * status words, not pointers to PCM halves or addresses on another CPU. */
enum {
    CUE_LOADING = 0x2000, CUE_ACTIVE = 0x100,
    CUE_REBIND = 100, CUE_BUFFER = 1, CUE_START = 2, CUE_HELD = 4,
    CUE_SILENCE = 0x23a7
};

int dotr_bgm_request_cue(int cue, enum dotr_bgm_action action) {
    dotr_cue_state_t *state = dotr_cue_state(g_SDValue);
    if (!state || !(state->flags & 1) || !(state->services & 2)) return 0;
    if (action != DOTR_BGM_PLAY && action != DOTR_BGM_PREPARE) return 0;
    if (cue != CUE_SILENCE && !dotr_bgm_has_cue(cue)) return 0;

    state->next = cue;
    if (action == DOTR_BGM_PLAY && cue == state->current && cue != CUE_SILENCE) {
        if (state->flags & CUE_ACTIVE) {
            if (state->gain < 0x7fff || state->phase == CUE_REBIND)
                dotr_bgm_fade(0x100, 1);
            /* A renewed request for the current song cancels a pending
             * crossfade. Do not leave a rebind armed behind the fade. */
            state->phase = state->action = 0;
            state->flags &= ~CUE_LOADING;
            return 1;
        }
        /* A slow first read may still be filling the requested cue when
         * the event releases it. Don't stop and rebind that producer. */
        if (state->action == CUE_HELD ||
            (state->phase == 2 && (state->action & CUE_BUFFER))) {
            state->action = CUE_START;
            return 1;
        }
    }
    dotr_bgm_fade(0x100, 0);
    state->action = CUE_BUFFER | (action == DOTR_BGM_PLAY ? CUE_START : 0);
    state->phase = CUE_REBIND;
    state->flags |= CUE_LOADING;
    return 1;
}

int dotr_bgm_stop_cue(void) {
    dotr_cue_state_t *state = dotr_cue_state(g_SDValue);
    if (!state || !(state->services & 2) || dotr_bgm_stop() < 0) return 0;
    state->flags &= ~(CUE_LOADING | CUE_ACTIVE | 0x200);
    state->phase = state->action = 0;
    state->playing_id = -1;
    return 1;
}
