#ifndef DOTR_PRACTICE_CAMERA_STATE_H
#define DOTR_PRACTICE_CAMERA_STATE_H

/* Snapshot of game view 0 after dotr_apply_game_view(0) succeeds.
 * Matrices use the game's column-major layout. */
typedef struct {
    float world_to_view[4][4];
    float view_to_gs[4][4];
    float view_to_world_y[4];
    float gs_origin_x, gs_origin_y;
    float width, height, focal_distance, near_z, far_z;
} dotr_practice_camera_state_t;

int dotr_rhview_capture_practice(dotr_practice_camera_state_t *out);

#endif
