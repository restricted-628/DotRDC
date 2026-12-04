#ifndef DOTR_PRACTICE_ACTOR_ASSETS_H
#define DOTR_PRACTICE_ACTOR_ASSETS_H

#include "model_range.h"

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
    uint16_t tracks, cells, cursors;
} dotr_actor_surface_extent_t;

typedef struct {
    uint16_t slot, kind, xax, physical_id;
    uint16_t node_count;
    uint16_t body[DOTR_ACTOR_BODY_MEMBERS];
    dotr_actor_motion_extent_t motion[DOTR_ACTOR_MOTIONS];
    uint8_t surface_count;
    dotr_actor_surface_extent_t surface[DOTR_ACTOR_SURFACES];
} dotr_practice_actor_plan_t;

#endif
