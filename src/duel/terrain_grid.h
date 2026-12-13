#ifndef DOTR_TERRAIN_GRID_H
#define DOTR_TERRAIN_GRID_H

#include "dreamcast/duel_setup.h"
#include <errno.h>

/* Count once rather than rescanning all 49 cells for each bar. */
static inline int terrain_grid(dotr_terrain_grid_t *grid, const u8 *fields) {
    for (unsigned i = 0; i < 49; ++i) {
        unsigned field = fields[i];
        if (field >= 10) return -ERANGE;
        grid->field[i] = field;
        ++grid->count[field];
    }
    for (unsigned i = 0; i < 10; ++i)
        grid->width[i] = grid->count[i] * 84 / 49;
    return 0;
}
#endif
