#ifndef DOTR_PRACTICE_ASSETS_H
#define DOTR_PRACTICE_ASSETS_H

#include <dc/pvr_chunk_binding.h>
#include <dc/pvr_chunk_cache_asset.h>
#include "dreamcast/model_pose.h"
#include "model_range.h"

typedef struct {
    const void *data;
    size_t bytes;
} dotr_practice_span_t;

typedef struct {
    dotr_practice_span_t span;
    unsigned channels, frames;
} dotr_practice_motion_asset_t;

typedef struct {
    const pvr_chunk_cache_draw_t *geometry;
    dotr_practice_span_t skin, materials;
    const dotr_model_pose_node_t *skeleton;
    const dotr_model_node_sphere_t *root;
    unsigned slot, node_count;
    float translation_factor;
    dotr_practice_motion_asset_t motion[8];
    pvr_chunk_texture_table_view_t textures;
} dotr_practice_model_asset_t;

struct dotr_practice_asset_state;
typedef struct {
    struct dotr_practice_asset_state *state;
    uint32_t last_lease;
} dotr_practice_assets_t;

/* Keep a zero-initialized owner alive across scene/media changes. These
 * calls run on the scene/SzFile owner thread outside the file pump. */
int dotr_practice_assets_begin(dotr_practice_assets_t *owner, uint32_t medium, dotr_model_verify_t verify);
/* Use the original SetupDuel selector's model numbers in slot 5/6 order.
 * -ENOENT declines an unenrolled pair before I/O. A claimed pair remains
 * in this owner through ready, failure or retirement. The stage plus both
 * selected leaders become visible under one lease. */
int dotr_practice_assets_begin_selected(dotr_practice_assets_t *owner, uint32_t medium,
                                        dotr_model_verify_t verify, const int model_numbers[2]);

/* Service SzFile separately. Return -EAGAIN while pending, or zero only
 * after all enrolled models have verified CPU data and uploaded surfaces. */
int dotr_practice_assets_poll(dotr_practice_assets_t *owner, uint32_t medium);
/* One lease can feed all models in a frame. Release it after all CPU uses,
 * the last matching render COMPLETE and removal of the replayable bank. */
int dotr_practice_assets_acquire(dotr_practice_assets_t *owner, uint32_t medium, uint32_t *lease);
const dotr_practice_model_asset_t *dotr_practice_assets_model(const dotr_practice_assets_t *owner,
                                                              uint32_t lease, unsigned slot);
int dotr_practice_assets_release(dotr_practice_assets_t *owner, uint32_t lease);
/* Stop new acquisitions immediately. -EAGAIN retains all backing until the
 * file descriptor and frame leases retire. Call before PVR shutdown. */
int dotr_practice_assets_close(dotr_practice_assets_t *owner);

/* Prepare authored bounds and motion clocks from the held asset lease.
 * The setup owner keeps destination slots hidden and without RH0 backing
 * until this succeeds, then publishes game admission for the selected slots.
 * Clear clocks before replacing the slots or releasing their final owner.
 */
int dotr_practice_prepare_slots(const dotr_practice_assets_t *owner, uint32_t lease);
void dotr_practice_clear_slot_clocks(const dotr_practice_assets_t *owner, uint32_t lease);

/* Prepare an owned draw cache from authenticated Compact streams. Free the
 * returned memory after the last CPU draw uses it. The prepared cache owns
 * its decoded corners and source-index map and does not borrow the streams. */
int dotr_practice_build_geometry(pvr_chunk_cache_draw_t *draw, void **memory,
                                 dotr_practice_span_t vertex, dotr_practice_span_t polygon,
                                 const dotr_model_node_sphere_t *root);

/* Build a native header for an admitted stripped material. The caller owns
 * pass/depth/fog policy in base and caches the result until surface rebind. */
int dotr_practice_compile_material(pvr_material_t *out, const dotr_practice_model_asset_t *model,
                                  unsigned strip, const pvr_poly_cxt_t *base);

#endif
