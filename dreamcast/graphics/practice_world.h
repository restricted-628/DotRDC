#ifndef DOTR_PRACTICE_WORLD_H
#define DOTR_PRACTICE_WORLD_H

#include "practice_world_frame.h"

/* Keep two complete hands plus two extra small surfaces per frame. The
 * eight reclaimed field-sized slots cover 20 distinct board cards plus
 * two changes while the preceding frame still has its textures pinned. */
enum {
    DOTR_PRACTICE_WORLD_BANKS = DOTR_FLIP_WORLD_BANKS,
    DOTR_PRACTICE_HAND_SLOTS = DOTR_PRACTICE_WORLD_BANKS * (DOTR_HAND_CARD_COUNT + 2),
    DOTR_PRACTICE_FIELD_SLOTS = 2 * (5 + 5) + 2,
};
_Static_assert((DOTR_PRACTICE_HAND_SLOTS * DOTR_SMALL_CARD_WORDS +
                DOTR_PRACTICE_FIELD_SLOTS * DOTR_FIELD_CARD_WORDS) * sizeof(uint16_t)
               <= 1376 * 1024, "duel card surfaces exceed their VRAM budget");

#ifdef DOTR_DREAMCAST_BATTLE_WORLD
int dotr_practice_world_battle_enter(unsigned stage, uint32_t medium, dotr_model_verify_t verify);
int dotr_practice_world_battle_leave(void);
#endif

typedef struct {
    dotr_practice_world_frame_t frames[DOTR_PRACTICE_WORLD_BANKS];
    dotr_practice_frame_sources_t sources;
    dotr_practice_frame_buffers_t buffers[DOTR_PRACTICE_WORLD_BANKS];
    const dotr_duel_card_skin_view_t *backs;
    dotr_practice_world_frame_t *pending, *scratch_frame;
    unsigned live;
    void *published[DOTR_PRACTICE_WORLD_BANKS];
    int (*finish_close)(void);
    int failure;
    bool armed, copy_packets;
} dotr_practice_world_t;

/* Install a zero-initialized, stable owner before opening the native
 * display, so the required four-pass layout is chosen at PVR init. This
 * does not claim mode 1 until real setup admits all its draw families. */
int dotr_practice_world_install(dotr_practice_world_t *owner);
int dotr_practice_world_select(dotr_practice_world_t *owner, int (*finish_close)(void));

/* The mode setup owns the selected route and the scoped assets. Arm
 * only when those owners are ready and actors/effects cover the route.
 * The optional verified back views and packet buffers remain borrowed
 * until display close. The last hook closes the supplied media owners. */
int dotr_practice_world_arm(dotr_practice_world_t *owner, const dotr_practice_frame_sources_t *sources,
                            const dotr_practice_frame_buffers_t buffers[DOTR_PRACTICE_WORLD_BANKS],
                            const dotr_duel_card_skin_view_t backs[2]);

/* The newest bank borrows the scratch arena until its next write. Older
 * banks own only the packet bytes still needed for replay. */
int dotr_practice_world_arm_shared(dotr_practice_world_t *owner,
                                   const dotr_practice_frame_sources_t *sources,
                                   const dotr_practice_frame_buffers_t *scratch);

#endif
