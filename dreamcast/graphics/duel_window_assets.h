#ifndef DOTR_DUEL_WINDOW_ASSETS_H
#define DOTR_DUEL_WINDOW_ASSETS_H

#include <dc/pvr.h>

enum { DOTR_DUEL_WINDOWS_SURFACES = 2, DOTR_DUEL_WINDOWS_FRAMES = 3 };

typedef struct {
    pvr_txr_surface_t surfaces[DOTR_DUEL_WINDOWS_SURFACES];
    uint32_t palette[512];
    uint32_t frames[DOTR_DUEL_WINDOWS_FRAMES];
    uint32_t medium, generation, last_frame;
    unsigned bank, chunk, phase;
    int failure;
    bool active;
    const struct dotr_practice_palette *practice;
} dotr_duel_window_assets_t;

typedef struct {
    const pvr_txr_surface_t *surfaces;
    unsigned first_bank;
    uint32_t generation;
} dotr_duel_window_view_t;

/* The scene chooses two adjacent PAL8 banks. Admission can load while an
 * outgoing screen owns those entries. Only activate after that owner and
 * its last sampling ticket have retired. */
int dotr_duel_windows_begin(dotr_duel_window_assets_t *owner, uint32_t medium,
                             unsigned first_bank, uint32_t *generation);
/* The Storage reader delivers five verified chunks: member 0 at offset 0,
 * then a low/high pair for each of members 1 and 2. Practice prefixes
 * each low half with a 2 KiB private book and uses member 0 for actors. The upload
 * borrows the chunk until this call returns. */
int dotr_duel_windows_write(dotr_duel_window_assets_t *owner, uint32_t generation,
                             uint32_t medium, unsigned member, size_t offset,
                             const void *data, size_t bytes);
int dotr_duel_windows_target(dotr_duel_window_assets_t *owner,uint32_t generation,
                              uint32_t medium,unsigned member,size_t offset,size_t bytes,
                              pvr_txr_surface_t **surface);
int dotr_duel_windows_received(dotr_duel_window_assets_t *owner,uint32_t generation,
                                uint32_t medium,unsigned member,size_t offset,size_t bytes);
int dotr_duel_windows_ready(const dotr_duel_window_assets_t *owner, uint32_t medium);

/* Capture can compile headers against reserved bank numbers before
 * activation. Present must activate before submitting a sampling list,
 * with exclusive ownership of the chosen entries and ARGB8888 format.
 * Retain that ownership across bank replays until close succeeds. */
int dotr_duel_windows_acquire(dotr_duel_window_assets_t *owner, uint32_t medium,
                               dotr_duel_window_view_t *view);
int dotr_duel_windows_activate(dotr_duel_window_assets_t *owner, uint32_t frame_generation);
int dotr_duel_windows_release(dotr_duel_window_assets_t *owner, uint32_t frame_generation);
/* The caller cancels/drains the named reader and retires matching
 * sampling tickets. Close stops acquisitions and retains live views. */
int dotr_duel_windows_close(dotr_duel_window_assets_t *owner);

#endif
