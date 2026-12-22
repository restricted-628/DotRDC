#ifndef DOTR_TITLE_ROSE_H
#define DOTR_TITLE_ROSE_H

#include <stdint.h>
#include <stdbool.h>

typedef struct { float focal_x, focal_y; } dotr_title_rose_camera_t;

/* Resolve the source view lens, including the current display aspect factor. */
int dotr_game_title_rose_camera(dotr_title_rose_camera_t *out);

/* Copied at game draw time. A negative frame selects the authored rest pose. */
typedef struct {
    float frame, position[3], scale[3];
    int32_t rotation[3], local_rotation[3];
    float light_gain[2];
    uint8_t rgba[4], blend_modes, fog_enabled, overlay_alpha;
} dotr_title_rose_input_t;

/* 1 drawable, 0 suppressed by the source slot, negative for unhandled input. */
int dotr_game_title_rose(unsigned side, dotr_title_rose_input_t *out);

/* Cold title uses source material intensity with all scene lights disabled. */
int dotr_game_title_rose_unlit(void);
#endif
