#ifndef DOTR_SOUND_STATE_H
#define DOTR_SOUND_STATE_H

/* Shared by the game-thread cue requests, the KOSdec pump and the bank
 * owner. The first two words are the game status and service masks. */
struct dotr_group_request {
    unsigned slot;
    int group;
    unsigned member;
};

struct dotr_group_queue {
    unsigned char write, read;
    struct dotr_group_request entries[8];
};

typedef struct __attribute__((may_alias)) {
    int flags, services;
    int current, phase, gain, action, next, playing_id;
    int output_type;
    int bank_active, bank_slot;
    struct dotr_group_queue banks;
    int ambience_state[2], ambience_id[2];
    int ambience_busy, ambience_pending;
} dotr_sound_state_t;

static inline dotr_sound_state_t *dotr_sound_state(int *work) {
    return (dotr_sound_state_t *)work;
}

#if defined(DOTR_DC_ADX_BGM) && defined(DOTR_DC_SFX_BANKS) && defined(DOTR_DC_SFX_VOICES)
#define DOTR_NATIVE_SOUND_STATE
#endif

/* Standalone ADX comparison guests can still share their work area with
 * the old transfer queues. The game build uses the compact state above. */
#if defined(DOTR_DC_ADX_BGM) && !defined(DOTR_NATIVE_SOUND_STATE)
typedef struct __attribute__((may_alias)) {
    int flags, services, reserved[0x77 - 2];
    int current, unused, phase, pending, gain, pad[3], action;
    int gap[0x892 - 0x80], next, spare[2], playing_id;
} dotr_cue_state_t;
#else
typedef dotr_sound_state_t dotr_cue_state_t;
#endif

static inline dotr_cue_state_t *dotr_cue_state(int *work) {
    return (dotr_cue_state_t *)work;
}

#endif
