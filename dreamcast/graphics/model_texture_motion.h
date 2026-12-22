#ifndef DOTR_MODEL_TEXTURE_MOTION_H
#define DOTR_MODEL_TEXTURE_MOTION_H

#include <stddef.h>
#include <stdint.h>

/* The host cooker resolves atlas cells and validates spans once per asset.
 * Each live model instance owns its cursors. A successful texture load
 * begins with the primary image and applies the returned copies in order. */
typedef struct {
    uint16_t x, y;
} dotr_atlas_point_t;

typedef struct {
    uint8_t kind, counted, animation_mask, cells;
    uint16_t period, second, first_cell;
    uint16_t width, height, dst_x, dst_y;
} dotr_texture_track_t;

typedef struct {
    uint32_t counter;
    int8_t cell, direction;
    uint8_t enabled, time;
} dotr_texture_cursor_t;

typedef struct {
    uint16_t src_x, src_y, dst_x, dst_y, width, height;
} dotr_texture_copy_t;

/* One call per admitted SzModel_LoadTexture_Pipe occurrence. The caller
 * passes the integer animation frame from the game's clock. Paused and
 * stoned objects use the unchanged base image. Output capacity is checked
 * before any cursor changes so a rejected preparation can be retried. */
int dotr_texture_motion_load(const dotr_texture_track_t *tracks, size_t count,
                             const dotr_atlas_point_t *cells, dotr_texture_cursor_t *cursors,
                             unsigned animation, uint32_t frame, int paused_or_stoned,
                             dotr_texture_copy_t *out, size_t capacity);

#endif
