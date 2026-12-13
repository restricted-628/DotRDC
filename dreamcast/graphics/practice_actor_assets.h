#ifndef DOTR_PRACTICE_ACTOR_ASSETS_H
#define DOTR_PRACTICE_ACTOR_ASSETS_H

#include "model_range.h"
#include "model_texture_motion.h"

#include <stdbool.h>

enum {
    DOTR_ACTOR_VERTEX, DOTR_ACTOR_POLYGON, DOTR_ACTOR_SKELETON,
    DOTR_ACTOR_SKIN, DOTR_ACTOR_MATERIAL, DOTR_ACTOR_BOUNDS, DOTR_ACTOR_BODY_MEMBERS,
    DOTR_ACTOR_MOTIONS = 8,
    DOTR_ACTOR_SURFACES = 11,
    DOTR_ACTOR_TEXTURE_TRACKS = 4,
    DOTR_ACTOR_FIRST_UNIT_SLOT = 20,
    DOTR_ACTOR_FIRST_LEADER_SLOT = 30,
    DOTR_ACTOR_SLOT_LIMIT = 32,
    DOTR_ACTOR_NO_EXTENT = UINT16_MAX
};

typedef struct {
    uint16_t extent;
    uint16_t frames;
    uint8_t channels;
} dotr_actor_motion_extent_t;

typedef struct {
    uint16_t extent, width, height;
} dotr_actor_surface_extent_t;

/* A moving surface either selects a whole alternate or uses sparse
 * per-strip UV views of one immutable atlas. */
typedef struct {
    uint16_t destination, source, bytes;
} dotr_actor_texture_run_t;

typedef struct {
    uint16_t first, end, group;
} dotr_actor_uv_span_t;

typedef struct {
    uint16_t sx, sy, dx, dy;
    int16_t u, v;
    bool transpose;
} dotr_actor_uv_view_t;

typedef struct {
    const dotr_atlas_point_t *cells;
    const dotr_actor_uv_span_t *spans;
    const dotr_actor_uv_view_t *views;
    uint16_t side;
    uint8_t span_count, view_count, base[2];
    dotr_model_extent_t image;
} dotr_actor_atlas_t;

typedef struct {
    uint8_t surface, track_count;
    bool whole_upload;
    const dotr_texture_track_t *tracks;
    dotr_atlas_point_t cell;
    const dotr_actor_texture_run_t *runs;
    size_t count;
    const dotr_actor_atlas_t *atlas;
} dotr_actor_texture_plan_t;

typedef struct {
    uint16_t slot, kind, xax, physical_id;
    uint16_t node_count;
    uint16_t body[DOTR_ACTOR_BODY_MEMBERS];
    dotr_actor_motion_extent_t motion[DOTR_ACTOR_MOTIONS];
    const void *inline_bounds;
    uint8_t surface_count;
    dotr_actor_surface_extent_t surface[DOTR_ACTOR_SURFACES];
    const dotr_actor_texture_plan_t *animation;
    /* Independent VQ motion alongside a whole-surface alternate. */
    const dotr_actor_texture_plan_t *secondary;
} dotr_practice_actor_plan_t;

#endif
