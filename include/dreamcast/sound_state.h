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

typedef dotr_sound_state_t dotr_cue_state_t;

static inline dotr_cue_state_t *dotr_cue_state(int *work) {
    return (dotr_cue_state_t *)work;
}

#endif
