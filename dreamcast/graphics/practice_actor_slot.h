#ifndef DOTR_PRACTICE_ACTOR_SLOT_H
#define DOTR_PRACTICE_ACTOR_SLOT_H

#include "practice_actor_assets.h"
#include "practice_assets.h"
#include "practice_palette.h"

enum { DOTR_ACTOR_SLOT_WARM = 1, DOTR_ACTOR_FRAME_LEASES = 3 };

typedef struct {
    const dotr_practice_actor_plan_t *plan;
    unsigned slot;
    dotr_practice_span_t body[DOTR_ACTOR_BODY_MEMBERS];
    dotr_practice_motion_asset_t motion[DOTR_ACTOR_MOTIONS];
    pvr_chunk_texture_table_view_t textures, animated_textures;
    const dotr_sheet_state_t *sheet;
    /* Board only: motion[] describes all authored clips. The game thread
     * owns these mutable spans until synchronous pose sampling finishes;
     * render banks retain packets, not pointers into the motion data. */
    const dotr_practice_span_t *resident;
    uint16_t idle_reach; /* cooked clip-zero sphere, zero on older recipes */
} dotr_practice_actor_view_t;

struct dotr_practice_actor_state;
typedef struct {
    struct dotr_practice_actor_state *state;
    uint32_t sequence;
    bool board;
} dotr_practice_actor_slot_t;

/* Keep the zero-initialized owner on the game thread. Units use slots
 * 20-29; either leader can reuse a verified unit's exact XAX/physical pair.
 * Slot 32 accepts only the summon page (kind 6, XAX 737, physical 671).
 * An unenrolled request returns -ENOENT before starting I/O. */
int dotr_practice_actor_slot_begin(dotr_practice_actor_slot_t *owner, unsigned slot, unsigned kind,
                                   unsigned xax, unsigned physical_id, uint32_t medium,
                                   dotr_model_verify_t verify);

/* Select once after both leader admissions, before the first surface read. */
const dotr_practice_palette_t *dotr_practice_actor_select_palette(
    const dotr_practice_actor_slot_t *left, const dotr_practice_actor_slot_t *right,
    const dotr_practice_palette_t *profiles, size_t count);

/* Poll outside SzFile's callback and service SzFile separately. A poll
 * may retire a member and queue the next one, never two writers. Success
 * verifies the body and initial surfaces. Board slots start with clip 0;
 * request the live pose mask before each new capture.
 * The caller publishes game slot data only after its draw bind succeeds. */
int dotr_practice_actor_slot_poll(dotr_practice_actor_slot_t *owner, uint32_t medium);
/* Release obsolete keys on every slot before the first cold allocation. */
void dotr_practice_actor_slot_trim(dotr_practice_actor_slot_t *owner, unsigned mask);
/* Keep the active, blend and sampled trail clips. Retry a pending read
 * without advancing gameplay. Never change the mask during pose sampling. */
int dotr_practice_actor_slot_motion(dotr_practice_actor_slot_t *owner, uint32_t medium,
                                    unsigned mask);
int dotr_practice_actor_slot_acquire(dotr_practice_actor_slot_t *owner, uint32_t medium,
                                     const dotr_practice_actor_view_t **view, uint32_t *lease);

/* A successful prepare attaches the draw mesh to the same owner as the
 * sampled surfaces. Call after poll succeeds and before making the game
 * slot visible. This retires the raw vertex/polygon spans, so no views
 * may be held during the first call. Subsequent frame leases cover the
 * bound cache, remaining CPU data and sampled surfaces. */
int dotr_practice_actor_slot_prepare_mesh(dotr_practice_actor_slot_t *owner, uint32_t medium,
                                          const pvr_poly_cxt_t *base, const dotr_practice_palette_t *palette);
const struct dotr_practice_actor_mesh *dotr_practice_actor_slot_mesh(const dotr_practice_actor_slot_t *owner,
                                                                     uint32_t lease);

/* Advance the original texture track once for the source draw and select
 * the held base, animated mesh or per-region atlas views. Do not call
 * during render-ticket retries. All textures remain immutable. */
int dotr_practice_actor_slot_texture_draw(dotr_practice_actor_slot_t *owner, uint32_t lease,
    unsigned animation, uint32_t frame, bool paused_or_stoned, bool *animated, uint8_t views[2]);

/* Preview without advancing any live cursor. Returns zero for primary,
 * a positive material/sheet phase, or a negative error. */
int dotr_practice_actor_slot_texture_preview(const dotr_practice_actor_slot_t *owner,
    uint32_t lease, unsigned animation, uint32_t frame, bool paused_or_stoned);

/* A captured frame releases only after every bank replay has retired. */
int dotr_practice_actor_slot_release(dotr_practice_actor_slot_t *owner, uint32_t lease);

/* Release unowned board data after the last retiring slot drains. */
void dotr_practice_actor_cache_clear(void);

/* Stop acquisitions, cancel any pending read and retain the owner across
 * -EAGAIN until both the exact read and all frame loans are retired.
 * Close before PVR shutdown. */
int dotr_practice_actor_slot_close(dotr_practice_actor_slot_t *owner);

#endif
