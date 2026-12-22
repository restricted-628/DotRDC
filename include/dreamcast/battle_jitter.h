#ifndef DOTR_BATTLE_JITTER_H
#define DOTR_BATTLE_JITTER_H
#include <stdint.h>

enum { DOTR_JITTER_TILTED, DOTR_JITTER_CLOUD, DOTR_JITTER_ROW, DOTR_JITTER_FRONT_ROW,
       DOTR_JITTER_SMOKE, DOTR_JITTER_TURN_ROW, DOTR_JITTER_DARK_ROW, DOTR_JITTER_BACK_ROW,
       DOTR_JITTER_SWAY0, DOTR_JITTER_SWAY1, DOTR_JITTER_SWAY2 };

/* Synchronous borrow: the renderer consumes all samples before the next
 * node changes the scene origin. No overlay pointers survive the call. */
typedef struct {
    const void *sine;
    const int8_t *samples;
    float origin[4], half;
    int16_t base, scale, spin, tilt;
    uint8_t rgba[4];
    unsigned frame, count, turn;
    /* The original little-endian additive word was always 0 or 1. */
    uint16_t additive, pattern;
} dotr_battle_jitter_t;
#ifdef __sh__
_Static_assert(sizeof(dotr_battle_jitter_t) == 56, "fixed-member particle interface");
#endif

void dotr_battle_jitter_emit(const dotr_battle_jitter_t *draw);

#ifdef DOTR_BATTLE_NATIVE_JITTER
/* The independent animation controllers share this node prefix.
 * Read fields by byte offset: the original node declarations disagree
 * on types and alignment, and some name only the callback word. */
static inline void dotr_spinning_node(const void *node, const void *sine,
        const void *samples, float x, float y, float z,
        unsigned frame, unsigned count, unsigned turn, unsigned additive, unsigned pattern) {
    const uint8_t *p = node;
    dotr_battle_jitter_t draw = {
        .sine = sine, .samples = samples, .origin = {x, y, z, 1},
        .frame = frame, .count = count, .turn = turn, .additive = additive, .pattern = pattern,
    };
    __builtin_memcpy(&draw.base, p + 8, 2);
    __builtin_memcpy(&draw.half, p + 0x48, 4);
    __builtin_memcpy(&draw.scale, p + 0x50, 2);
    __builtin_memcpy(&draw.spin, p + 0x5a, 2);
    __builtin_memcpy(&draw.tilt, p + 0x5c, 2);
    __builtin_memcpy(draw.rgba, p + 0x60, 4);
    dotr_battle_jitter_emit(&draw);
}

static inline void dotr_jitter_node(const void *node, const void *sine,
        const void *samples, float x, float y, float z,
        unsigned frame, unsigned count, unsigned turn, unsigned additive) {
    dotr_spinning_node(node,sine,samples,x,y,z,frame,count,turn,additive,DOTR_JITTER_TILTED);
}

/* B350/B538 initialize eight UV modes once. The per-node random draw
 * at 0xbe advances the game RNG but does not select the corners. */
static inline unsigned dotr_row_turns(const int16_t modes[8]) {
    unsigned turns = 0;
    for (unsigned i=0; i<8; ++i) turns |= (modes[i] & 3u) << (2*i);
    return turns;
}

static inline void dotr_oriented_row_node(const void *node, const void *sine,
        const void *samples, unsigned frame, unsigned count, unsigned pattern, unsigned turns) {
    const uint8_t *p = node;
    int16_t xyz[3], half;
    __builtin_memcpy(xyz, p, sizeof(xyz));
    __builtin_memcpy(&half, p + 0x38, 2);
    dotr_battle_jitter_t draw = {
        .sine = sine, .samples = samples, .origin = {xyz[0], xyz[1], xyz[2], 1},
        .frame = frame, .count = count, .half = half,
        .pattern = pattern, .turn = turns,
    };
    __builtin_memcpy(&draw.base, p + 8, 2);
    __builtin_memcpy(&draw.scale, p + 0x30, 2);
    __builtin_memcpy(draw.rgba, p + 0x28, 4);
    dotr_battle_jitter_emit(&draw);
}

static inline void dotr_row_node(const void *node, const void *sine,
        const void *samples, unsigned frame, unsigned count, unsigned front) {
    dotr_oriented_row_node(node, sine, samples, frame, count,
        front ? DOTR_JITTER_FRONT_ROW : DOTR_JITTER_ROW, 0);
}
#endif
#endif
