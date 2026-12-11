#ifndef DOTR_BATTLE_SPRITE_H
#define DOTR_BATTLE_SPRITE_H
#include <stdint.h>

/* One battle billboard. Texture is a slot in the producing model's
 * effect-texture set, never a GS address or an RH2 pointer. */
typedef struct {
    int16_t rect[4];                 /* x, y, width, height in source texels */
    int16_t width, height, orientation;
    uint8_t model_texture, rgba[4];
    int32_t rotation[3];
    float position[3];
} dotr_battle_sprite_t;

typedef struct {
    uint16_t x, y, u, v;             /* pixel / texel sixteenths */
    float reciprocal_w;
} dotr_battle_sprite_vertex_t;

typedef struct {
    dotr_battle_sprite_vertex_t vertex[4];
    uint8_t rgba[4], model_texture;
    int32_t order;
} dotr_battle_sprite_quad_t;

/* B272 uses additive blending and projected depth. Returns 1 on draw,
 * 0 when clipped, negative on invalid input. No partially written quad. */
int dotr_battle_sprite_project(const dotr_battle_sprite_t *, const float matrix[16],
                              dotr_battle_sprite_quad_t *);
void dotr_battle_sprite_record(const dotr_battle_sprite_t *);
#endif
