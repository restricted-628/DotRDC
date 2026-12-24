#ifndef DOTR_SFX_DEVICE_H
#define DOTR_SFX_DEVICE_H
#include <stdint.h>

#if defined(DOTR_DC_FLYCAST_STAGE_SFX) || defined(DOTR_DC_FLYCAST_MONSTER_SFX)
#define DOTR_DC_SFX_RING_WORKER
/* Suspend off-voice DMA before handing sound ownership to a movie. */
int dotr_stage_hold_prefill(int hold);
#endif

/* Owned by the game service thread. One incoming bank, four published
 * slots. group is the gameplay ID, member is the resolved archive index. */
int dotr_sfx_device_begin(unsigned slot,int group,unsigned member);
/* Main_Init only, before the media executor, BGM or voice service starts. */
int dotr_sfx_device_begin_boot(void);
/* Restore the view of an already uploaded matching group/member. Call when
 * the game transfer queue is idle and the selection does not force a reload.
 * Success does no I/O, allocates nothing and leaves any sample loan intact. */
int dotr_sfx_device_reselect(unsigned slot,int group,unsigned member);
/* 0: still owned (including unconfirmed retirement), 1: published, -1: failed. */
int dotr_sfx_device_poll(void);
int dotr_debug_system_cues(void);
int dotr_sfx_device_ready(unsigned slot,int group);
#ifdef DOTR_DC_FLYCAST_MONSTER_SFX
/* Physical member of the captured source, or zero if unavailable. */
int dotr_sfx_device_monster_source(unsigned slot,int group);
/* Poll/request retirement of long voices from this bank only. */
int dotr_sfx_retire_monster(unsigned slot);
#endif
struct dotr_device_sample {
    uint32_t address, frames, loop_start;
    uint8_t policy[6];
#ifdef DOTR_DC_FLYCAST_MONSTER_POOL
    uint16_t sample_id;
#endif
};
/* Obtaining a playable ARAM address pins the generation. Neither key-off
 * admission nor elapsed time proves last read. Until a checked voice owner
 * can establish retirement, replacement/teardown of a lent bank refuses. */
int dotr_sfx_device_sample(unsigned slot,int group,unsigned cue,struct dotr_device_sample *out);
#ifdef DOTR_DC_FLYCAST_BANK_REUSE
/* Game-thread commit of a managed START loan before processing its receipt. */
void dotr_sfx_device_lend_managed(unsigned slot);
/* Qualify all admitted borrowers for an owned arena rewrite on Flycast.
 * Keeps allocations reserved and leaves unrelated voices playing. */
int dotr_sfx_retire_bank(unsigned slot,uint32_t begin,uint32_t bytes);
#endif
int dotr_sfx_device_clear(void);
/* An incoming disc image or SPU write is still owned by the bank worker. */
int dotr_sfx_device_busy(void);
/* Validate both requested cue IDs without lending an address. */
int dotr_sfx_device_pair(unsigned slot,unsigned cue,unsigned second,int *group,
                         struct dotr_device_sample *sample);
int dotr_sfx_play(unsigned slot,unsigned cue,unsigned second,unsigned volume,
                  unsigned pan,unsigned send,int once,int mono);
int dotr_sfx_stop(int bank,int cue);
int dotr_sfx_watch(void);
/* All started voice generations must be observed key-off. Returns 0 or
 * -1 with errno. This preserves banks, sample loans and port reservations. */
int dotr_sfx_quiesce(void);
#ifdef DOTR_DC_FLYCAST_CLOUD_SFX
/* Game-thread admission at the authored event boundary. 1 accepts both
 * cues, 0 defers without attempting START, -1 requires error handling.
 * An attempted partial failure remains owned through checked STOP. */
int dotr_sound_cloud_pair(void);
/* Error from a failed admitted playback, sticky for the owned reservation. */
int dotr_sfx_cloud_error(void);
/* Native sound owner entry points. Call the higher-level game hook above
 * for scene admission, which also checks the movie and game gates. */
int dotr_sfx_cloud_start(void);
void dotr_sfx_cloud_tick(void);
int dotr_sfx_cloud_quiesce(void);
#endif
#endif
