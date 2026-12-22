#ifndef DOTR_EFFECT_BOARD_FAN_H
#define DOTR_EFFECT_BOARD_FAN_H
#include "dreamcast/c513_draw.h"
#include "dreamcast/effect_radial_cell.h"

/* Both board effects use a type-1 fan and vertical integer animation.
 * Preserve the work area's clock, including invisible and clipped frames. */
static inline void dotr_board_frame(dotr_radial_model_t *m, int type, unsigned flags,
                                    const void *center, const void *outline, const void *view) {
    unsigned cell = (unsigned)m->h50;
    if(type != 1 || (flags & 0xf00000) || cell >= 2 || m->r[4] || m->r[5] ||
       m->r[6] != 128 || m->r[7] != 64 || m->color.r != 128 || m->color.g != 128 ||
       m->color.b != 128 || !dotr_radial_tick_vertical(m,32,1)) {
        dotr_practice_board_fan(NULL,NULL,NULL,0,0);
        return;
    }
    dotr_practice_board_fan(center,outline,view,m->color.a,cell);
}
#endif
