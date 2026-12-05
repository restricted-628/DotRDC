#ifndef DOTR_KOS_SFX_STAGE_H
#define DOTR_KOS_SFX_STAGE_H

#if defined(DOTR_DC_FLYCAST_STAGE_SFX) && defined(DOTR_DC_FLYCAST_MONSTER_SFX)
#error Select one private SFX ring profile.
#endif

#if defined(DOTR_DC_FLYCAST_MONSTER_M168) && !defined(DOTR_DC_FLYCAST_MONSTER_SFX)
#error The private M168 control needs the monster worker.
#endif

#include <dc/sound/playback.h>
#include "dreamcast/sfx_device.h"
#include <stdint.h>

enum { STAGE_OBSERVE_MS=40, STAGE_REPLACEMENT_MS=SND_PLAYBACK_TIMEOUT_MS+2*STAGE_OBSERVE_MS+8 };

/* Game submits ownership of its own managed port. The worker publishes
 * only the latest request's state. A refusal admits no work and keeps
 * the previously established ownership. */
enum dotr_stage_status {
    DOTR_STAGE_PENDING,
    DOTR_STAGE_PLAYING,
    DOTR_STAGE_RETURNED
};

struct dotr_sfx_bank;

struct dotr_stage_receipt {
    snd_port_t port;
    uint32_t session, start_token, command_token, address, frames;
    unsigned rejected;
};

/* Capture the validated source pair before the SFB staging is dropped.
 * Existing captures remain immutable while the worker owns any PCM. */
#ifndef DOTR_DC_FLYCAST_MONSTER_POOL
int dotr_stage_prepare(const struct dotr_sfx_bank *bank,int member);
#endif

 /* Zero enqueues a finite primary cue and transfers port servicing.
 * The port is never closed by the stage worker. The caller has already
 * run the common voice selection and validated the authored bank.
 * On refusal return -1 and preserve any existing worker ownership. */
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
enum { DOTR_CARD_LONG_CUE = 87, DOTR_CARD_LONG_FRAMES = 75320 };
int dotr_stage_submit_pool(unsigned voice,unsigned slot,int group,unsigned cue,
                           const snd_channel_config_t *config,unsigned old_slot,
                           const struct dotr_stage_receipt *predecessor,unsigned *frames);
#else
int dotr_stage_submit(unsigned voice,unsigned cue,
                      const struct dotr_stage_receipt *predecessor);
#endif

/* PLAYING requires an attributed START, matching ring and a positive
 * fetch on the new disjoint PCM range. RETURNED additionally requires
 * attributed STOP and retired host DMA/receipt ownership. A negative
 * result preserves the borrow. Receipt reads are nondestructive.
 *
 * Set rejected only for a provably unattempted or classified unapplied
 * START with all admitted result and staging ownership retired. Report
 * the confirmed predecessor. For a stage predecessor, PLAYING keeps
 * servicing that ring and RETURNED requires its own checked STOP. Keep
 * rejected set for subsequent receipts of that request. For an ordinary
 * predecessor, RETURNED hands back unchanged session/START/last-applied
 * command with zero address/frames. On a virgin port those identity
 * fields are all zero. Ambiguous submission or attribution retains the
 * borrow and may not report rejected. */
int dotr_stage_inspect(unsigned voice,struct dotr_stage_receipt *receipt);

/* Request a checked drain in queue order. A pending START remains
 * owned until resolved. Zero accepts or confirms the request.
 * Repeating this call makes no second STOP. */
int dotr_stage_stop(unsigned voice);
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
/* Retire a matching source bank. A canceled or rejected incoming START
 * must preserve a confirmed predecessor belonging to another bank. */
int dotr_stage_retire_pool(unsigned voice,unsigned slot);
#endif

#endif
