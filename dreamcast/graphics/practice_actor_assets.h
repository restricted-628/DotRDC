#ifndef DOTR_PRACTICE_ACTOR_ASSETS_H
#define DOTR_PRACTICE_ACTOR_ASSETS_H

#include "model_range.h"
#include "model_texture_motion.h"

enum {
    DOTR_ACTOR_VERTEX, DOTR_ACTOR_POLYGON, DOTR_ACTOR_SKELETON,
    DOTR_ACTOR_SKIN, DOTR_ACTOR_MATERIAL, DOTR_ACTOR_BOUNDS, DOTR_ACTOR_BODY_MEMBERS,
    DOTR_ACTOR_MOTIONS = 8,
    DOTR_ACTOR_SURFACES = 8,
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

/* Authenticated single-cell track for actor texture zero. The cooker
 * resolves the Morton byte runs and the initial cursor is zero. */
typedef struct {
    uint16_t destination, source, bytes;
} dotr_actor_texture_run_t;

typedef struct {
    dotr_texture_track_t track;
    dotr_atlas_point_t cell;
    const dotr_actor_texture_run_t *runs;
    size_t count;
} dotr_actor_texture_plan_t;

typedef struct {
    uint16_t slot, kind, xax, physical_id;
    uint16_t node_count;
    uint16_t body[DOTR_ACTOR_BODY_MEMBERS];
    dotr_actor_motion_extent_t motion[DOTR_ACTOR_MOTIONS];
    uint8_t surface_count;
    dotr_actor_surface_extent_t surface[DOTR_ACTOR_SURFACES];
    const dotr_actor_texture_plan_t *animation;
} dotr_practice_actor_plan_t;

#endif
