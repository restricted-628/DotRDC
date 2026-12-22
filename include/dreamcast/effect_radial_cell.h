/* State shared by the radial effect overlays. The fixed offsets are
 * part of the saved effect work area, not a GS primitive layout. */
#ifndef DOTR_EFFECT_RADIAL_CELL_H
#define DOTR_EFFECT_RADIAL_CELL_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int16_t r[8]; /* current u/v, cell w/h, base u/v, atlas w/h */
    uint8_t pad10[0x20];
    float f30;
    struct { uint8_t b, g, r, a; } color;
    int32_t flags;
    uint8_t pad3c[12];
    int16_t h48, h4A, h4C, h4E, h50, h52; /* timer, delay, last, repeat length, frame, loop */
    uint8_t pad54[12];
} dotr_radial_model_t;

_Static_assert(sizeof(dotr_radial_model_t) == 0x60 &&
               offsetof(dotr_radial_model_t, flags) == 0x38 &&
               offsetof(dotr_radial_model_t, h48) == 0x48, "terrain animation work layout");

/* The selected producers use the vertical, integer-cell mode of LkAssignUVST.
 * Sample the current cell BEFORE ticking, even if projection later clips
 * every quad. There is no texture state to serialize on the game side. */
static inline int dotr_radial_tick_vertical(dotr_radial_model_t *m, int width, int flags) {
    if(m->flags != flags || m->r[2] != width || m->r[3] != 32 || m->r[7] < 32)
        return 0;
    const int rows = m->r[7] / 32;
    m->r[0] = m->r[4] + width * (m->h50 / rows);
    m->r[1] = m->r[5] + 32 * (m->h50 % rows);
    if(++m->h48 > m->h4A) {
        m->h48 = 0;
        if(++m->h50 > m->h4C) {
            if(m->h52 == 999)
                m->h50 = m->h4C - m->h4E + 1;
            else
                m->h52 = 1;
        }
    }
    return 1;
}
static inline int dotr_radial_cell_tick_width(dotr_radial_model_t *m, int width) {
    return dotr_radial_tick_vertical(m,width,0x80001);
}
static inline int dotr_radial_cell_tick(dotr_radial_model_t *m) {
    return dotr_radial_cell_tick_width(m,32);
}
#endif
