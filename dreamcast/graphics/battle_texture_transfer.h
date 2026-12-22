#ifndef DOTR_BATTLE_TEXTURE_TRANSFER_H
#define DOTR_BATTLE_TEXTURE_TRANSFER_H
#include <dc/pvr.h>
#include "battle_texture_plan.h"
#include "vram_read.h"

/* One transient transfer per I/O lane, not one reader per visible sprite.
 * The scene provides exclusive, immovable backing and (PAL8 only) an aligned
 * 1024-byte palette. They remain unsampled until take succeeds. A returned
 * surface borrows the storage; the scene owns palette admission, replay and
 * the matching last COMPLETE before rebinding, compacting or freeing it. */
typedef struct {
    dotr_vram_read_t disc;
    dotr_model_reader_t palette_reader;
    pvr_txr_surface_t pending;
    const dotr_battle_texture_plan_t *plan;
    const dotr_battle_image_t *image;
    uint32_t *palette;
    size_t offset;
    uint32_t generation;
    unsigned band;
    int error;
    bool ready, closing;
} dotr_battle_texture_transfer_t;

/* Zero initialize, use on the game thread, keep plan and storage alive.
 * capacity must include the final sector tail. Empty slots refuse before I/O. */
int dotr_battle_texture_begin(dotr_battle_texture_transfer_t *,
    const dotr_battle_texture_plan_t *, unsigned model, unsigned slot,
    pvr_ptr_t backing, size_t capacity, uint32_t *palette, size_t palette_bytes);
int dotr_battle_texture_poll(dotr_battle_texture_transfer_t *);
int dotr_battle_texture_take(dotr_battle_texture_transfer_t *, pvr_txr_surface_t *empty);
int dotr_battle_texture_abort(dotr_battle_texture_transfer_t *);
#endif
