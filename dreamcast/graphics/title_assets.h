#ifndef DOTR_TITLE_ASSETS_H
#define DOTR_TITLE_ASSETS_H

#include <dc/pvr.h>

enum { DOTR_TITLE_SURFACES = 7 };
typedef struct {
    pvr_txr_surface_t surfaces[DOTR_TITLE_SURFACES];
    uint32_t palette[512];
    pvr_render_ticket_t ticket;
    uint64_t generation;
    uint32_t medium;
    unsigned first_bank, member, offset, state;
} dotr_title_assets_t;

/* One scene-thread owner per display. Zero initialize once and preserve its
 * generation across release/reopen. The display grants two consecutive PAL8
 * banks and compatible global ARGB8888 mode before committing. */
int dotr_title_assets_begin(dotr_title_assets_t *owner, uint32_t medium,
                            unsigned first_bank, uint64_t *generation);
/* Supply one verified sector-aligned range in manifest order. The call returns
 * after the blocking texture DMA (or CPU-side palette copy); no source loan escapes. */
int dotr_title_assets_write(dotr_title_assets_t *owner, uint64_t generation,
                            uint32_t current_medium, unsigned member, size_t member_offset,
                            const void *verified_data, size_t bytes);
/* Reserve the next unsampled texture slice. Mark it received only after
 * the matching direct request retires and verifies. Member zero is a CLUT. */
int dotr_title_assets_target(dotr_title_assets_t *owner, uint64_t generation,
                             uint32_t medium, unsigned member, size_t offset,
                             size_t bytes, void **target, size_t *capacity);
int dotr_title_assets_received(dotr_title_assets_t *owner, uint64_t generation,
                               uint32_t medium, unsigned member, size_t offset, size_t bytes);
int dotr_title_assets_commit(dotr_title_assets_t *owner, uint64_t generation, uint32_t current_medium);
/* Pin before issuing any sampling command. If tracked finish fails, keep the
 * pin: only a known successful submission provides an identity to retire. */
int dotr_title_assets_ready(const dotr_title_assets_t *owner, uint32_t medium);
int dotr_title_assets_pin(dotr_title_assets_t *owner, uint32_t medium);
int dotr_title_assets_pinned(const dotr_title_assets_t *owner, uint64_t generation);
int dotr_title_assets_submitted(dotr_title_assets_t *owner, const pvr_render_ticket_t *ticket);
int dotr_title_assets_retire(dotr_title_assets_t *owner);
/* Discard a partial admission or close after COMPLETE. The caller cancels
 * and retires its asynchronous reader separately. No CPU pointer is kept. */
int dotr_title_assets_close(dotr_title_assets_t *owner, uint64_t generation);

#endif
