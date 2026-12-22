#ifndef DOTR_BATTLE_SPRITE_CAPTURE_H
#define DOTR_BATTLE_SPRITE_CAPTURE_H
#include "dreamcast/battle_sprite.h"
#include <stddef.h>

/* Source-order capture, owned by the battle frame, before material binding and
 * sorting with other effects. Count is published only by successful finish. */
typedef struct {
    dotr_battle_sprite_quad_t *quads;
    size_t capacity, used;
    int error;
} dotr_battle_sprite_capture_t;
int dotr_battle_sprite_begin(dotr_battle_sprite_capture_t *, dotr_battle_sprite_quad_t *, size_t);
int dotr_battle_sprite_finish(dotr_battle_sprite_capture_t *, int invocation, size_t *count);
#endif
