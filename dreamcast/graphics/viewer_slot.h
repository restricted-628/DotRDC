#ifndef DOTR_VIEWER_SLOT_H
#define DOTR_VIEWER_SLOT_H

#include <dc/pvr.h>
#include "monster_viewer.h"
#include "vram_read.h"
#include "practice_actor_mesh.h"
#include "dreamcast/model_pose.h"

enum {
    DOTR_VIEWER_CPU_MEMBERS = DOTR_MONSTER_VIEWER_SURFACE0,
    DOTR_VIEWER_SURFACES = DOTR_MONSTER_VIEWER_MEMBER_COUNT - DOTR_MONSTER_VIEWER_SURFACE0,
    DOTR_VIEWER_LEASES = 4,
    DOTR_VIEWER_WARM = 1,
};

typedef struct {
    const void *data;
    size_t bytes;
} dotr_viewer_cpu_span_t;

typedef struct {
    unsigned xax, physical_id;
    uint32_t medium;
    dotr_viewer_cpu_span_t cpu[DOTR_VIEWER_CPU_MEMBERS];
    pvr_txr_surface_t surface[DOTR_VIEWER_SURFACES];
    const dotr_model_pose_node_t *skeleton;
    const dotr_model_motion_tracks_t *idle_tracks;
    size_t node_count;
    const dotr_model_node_sphere_t *node_bounds;
    float translation_factor;
    const dotr_practice_model_draw_t *draw;
} dotr_viewer_assets_t;

/* Zero-initialize once and keep at the same address until close succeeds.
 * Calls are serialized with SzFile on the scene thread, outside its pump. */
typedef struct {
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    dotr_viewer_assets_t assets;
    dotr_practice_actor_mesh_t *mesh;
    pvr_chunk_texture_binding_t bindings[DOTR_VIEWER_SURFACES];
    void *destination;
    dotr_model_verify_t verify;
    uint32_t read_generation, next_lease, leases[DOTR_VIEWER_LEASES];
    unsigned phase, member;
    int failure;
    bool reader_leased, cancel_requested;
} dotr_viewer_slot_t;

/* Return 0 for a new admission, DOTR_VIEWER_WARM for an identical verified
 * binding, or negative errno. -ENOENT means not enrolled. A different
 * selection must close the old binding before opening a new one. */
int dotr_viewer_slot_begin(dotr_viewer_slot_t *slot, unsigned xax, unsigned physical_id,
                           uint32_t medium, dotr_model_verify_t verify);
/* CPU data uses SzFile. Four verified surface ranges go straight to final
 * VRAM. Pass the current medium on each call; service SzFile between polls.
 * Return -EAGAIN while acquiring, 0 when ready, otherwise a terminal error. */
int dotr_viewer_slot_poll(dotr_viewer_slot_t *slot, uint32_t medium);
/* Acquire the immutable slot-29 draw and its sampled surfaces together.
 * The Compact cache replaces the raw vertex and polygon spans at bind. */
int dotr_viewer_slot_acquire(dotr_viewer_slot_t *slot, uint32_t medium,
                             const dotr_viewer_assets_t **assets, uint32_t *lease);
/* Release only after the last CPU use or, for a captured display bank, after
 * the bank is no longer replayable and its last render reached COMPLETE. */
int dotr_viewer_slot_release(dotr_viewer_slot_t *slot, uint32_t lease);
/* Stop acquisition and request cancellation. Retry -EAGAIN after driving
 * SzFile and allowing the view/render owners to retire. Other errors retain
 * custody. Close the asset owner before shutting down the PVR allocator. */
int dotr_viewer_slot_close(dotr_viewer_slot_t *slot);

enum { DOTR_VIEWER_ROOM_MODELS = 5, DOTR_VIEWER_FADE_BOARDS = 10 };
typedef struct {
    float position[4], width, depth;
    unsigned alpha;
} dotr_viewer_fade_t;

typedef struct {
    dotr_field_packet_buffer_t opaque, cutout, translucent;
    /* Cell selected by the slot's own texture-load clock, never by placement. */
    unsigned cell[2];
    dotr_viewer_fade_t fades[DOTR_VIEWER_FADE_BOARDS];
    float center_y;
    bool has_center;
    uint32_t lease;
} dotr_viewer_frame_t;

/* After applying the viewer camera, capture the complete placement sequence.
 * Caller pins room slots 34..38 in order and supplies disjoint bank storage.
 * Publish only on success; keep the room and returned slot lease until the
 * last replay retires. The ordered pass still has to project the fade boards. */
int dotr_viewer_capture(dotr_viewer_frame_t *frame, dotr_viewer_slot_t *slot,
                        unsigned xax, uint32_t medium,
                        const dotr_practice_model_draw_t *const room[DOTR_VIEWER_ROOM_MODELS],
                        const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work);

#endif
