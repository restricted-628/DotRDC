#ifndef DOTR_C401_RIBBON_FTRV_H
#define DOTR_C401_RIBBON_FTRV_H

#include <stdint.h>

enum { DOTR_C401_RIBBON_SEGMENTS = 32 };

typedef union {
    float position[4];
    struct {
        float w;
        float q;
        uint16_t x, y;
        uint32_t z;
    } screen;
} dotr_c401_ribbon_vertex_t;

/* Replace each XYZW vertex in place with its divided attributes. A
 * depth of zero marks a rejected vertex. Matrix storage is 8-aligned.
 * The routine restores the caller's XMTRX before packet generation. */
void dotr_c401_project_ribbon(dotr_c401_ribbon_vertex_t *vertices, unsigned count,
                              const float matrix[4][4]);

#endif
