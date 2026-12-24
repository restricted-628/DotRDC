#ifndef DOTR_PRACTICE_ACTOR_ASSETS_H
#define DOTR_PRACTICE_ACTOR_ASSETS_H

#include "model_range.h"
#include "model_texture_motion.h"

#include <stdbool.h>

enum {
    DOTR_ACTOR_VERTEX, DOTR_ACTOR_POLYGON, DOTR_ACTOR_SKELETON,
    DOTR_ACTOR_SKIN, DOTR_ACTOR_MATERIAL, DOTR_ACTOR_BOUNDS, DOTR_ACTOR_BODY_MEMBERS,
    DOTR_ACTOR_MOTIONS = 8,
    DOTR_ACTOR_SURFACES = 15,
    DOTR_ACTOR_MAX_NODES = 230,
    DOTR_ACTOR_MAX_JOINTS = 162,
    DOTR_ACTOR_TEXTURE_TRACKS = 4,
    DOTR_ACTOR_TEXTURE_CURSORS = 10, /* four blink tracks and two three-track sheets */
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

/* The cooker maps local texture-copy clocks onto immutable UV windows.
 * Each simultaneous destination has its own lane; last active write wins. */
enum { DOTR_SHEET_TRACKS = 6, DOTR_SHEET_GROUPS = 12 };
typedef struct {
    uint8_t surface, graded;
    uint16_t width, height;
    dotr_model_extent_t image;
} dotr_sheet_image_t;
typedef struct {
    uint8_t track, lane;
    const uint8_t *indices;
} dotr_sheet_choice_t;
typedef struct { int16_t x, y; } dotr_sheet_shift_t;
typedef struct {
    uint16_t width, height, sheet_width, sheet_height, count, stride;
    const dotr_sheet_choice_t *choices;
    const dotr_sheet_shift_t *shifts;
} dotr_sheet_group_t;
typedef struct {
    uint16_t image_count, tracks_count, span_count, group_count;
    const dotr_sheet_image_t *images;
    const dotr_texture_track_t *tracks;
    const dotr_atlas_point_t *cells;
    const dotr_actor_uv_span_t *spans;
    const dotr_sheet_group_t *groups;
} dotr_sheet_program_t;
typedef struct {
    const dotr_sheet_program_t *program;
    struct { float u,v,du,dv,inv_width,inv_height; } uv[DOTR_SHEET_GROUPS];
} dotr_sheet_state_t;

typedef struct {
    uint16_t sx, sy, dx, dy;
    int16_t u, v;
    bool transpose;
} dotr_actor_uv_view_t;

typedef struct {
    const dotr_atlas_point_t *cells;
    bool vq;
    const dotr_actor_uv_span_t *spans;
    const dotr_actor_uv_view_t *views;
    uint16_t side;
    uint8_t span_count, view_count, base[2];
    dotr_model_extent_t image;
} dotr_actor_atlas_t;

/* Two independent material bits, or synchronized UV sheets. The latter
 * share a counted clock, not necessarily a common strip range or pitch. */
typedef struct {
    const dotr_atlas_point_t *cells;
    uint8_t phases, second, count;
    struct {
        uint16_t first, end;
        uint8_t surface, columns, pitch;
    } spans[4];
} dotr_actor_cycle_t;

typedef struct {
    uint8_t surface, track_count;
    bool whole_upload;
    const dotr_texture_track_t *tracks;
    dotr_atlas_point_t cell;
    const dotr_actor_texture_run_t *runs;
    size_t count;
    const dotr_actor_atlas_t *atlas;
    const dotr_actor_cycle_t *cycle;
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
    /* Independent sheet clocks alongside a whole-surface alternate. */
    const dotr_actor_texture_plan_t *secondary, *tertiary;
    const dotr_sheet_program_t *program;
    /* A polygon pinned by the viewer cannot carry an archive trailer. */
    struct { const uint16_t *words; size_t bytes; } inline_lod;
} dotr_practice_actor_plan_t;

#endif
