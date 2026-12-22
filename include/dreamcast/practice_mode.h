#ifndef DOTR_PRACTICE_MODE_H
#define DOTR_PRACTICE_MODE_H

enum { DOTR_SETUP_FIRST_PRACTICE = 1, DOTR_SETUP_DUEL };

/* Only the three matching scripted controllers enter via the lesson reveal. */
static inline int dotr_lesson_pair(unsigned left, unsigned right) {
    return left >= 0x20 && left <= 0x22 && left == right;
}

typedef struct {
    /* Zero claims this leader pair. -ENOENT declines before taking custody.
     * The owner starts its reads in the readiness tick after slot booking. */
    int (*begin)(const int leaders[2]);
    /* Zero requires publication by both the field and board actor owners.
     * -EAGAIN keeps the authored loading state pending. */
    int (*poll)(void);
    /* Stop new captures and wait for all file, view and render users of the
     * outgoing scene. Return -EAGAIN while custody remains. The caller must
     * drain the mode before another SetupDuel can reuse its slots. */
    int (*close)(void);
    /* Optional pair for a board with a full battle presenter. Enter must
     * publish the requested field before returning zero. Leave drains even
     * a partially entered field. -EAGAIN retries on the next game tick. */
    int (*battle_enter)(unsigned stage);
    int (*battle_leave)(void);
} dotr_practice_mode_t;

/* The installed descriptor stays valid until detached after mode close.
 * A build without the matching kind-5 actor hooks returns -ENOTSUP. */
int dotr_practice_mode_install(const dotr_practice_mode_t *owner);
int dotr_practice_mode_active(void);
int dotr_practice_mode_poll(void);
int dotr_practice_mode_close(void);
/* Called only while the retained board owns mode 1. */
int dotr_practice_battle_enter(unsigned stage);
int dotr_practice_battle_leave(void);
void dotr_game_practice_transition(int replace_mode);
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
/* Campaign pushes with 0, Custom Duel preserves its menu with 1. */
void dotr_game_push_duel(int keep_parent);
#endif

#endif
