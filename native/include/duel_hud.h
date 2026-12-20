#ifndef DOTR_DUEL_HUD_H
#define DOTR_DUEL_HUD_H
#include <assert.h>
#include <stdbool.h>
typedef struct {
    unsigned slide,side,turn;
    unsigned comparison_slide,comparison_x,comparison_z;
} duel_hud_t;
/* SzDuel_DrawWindow_Pipe's scalar window state, advanced by simulation.
 * slide0 is visible;128 is hidden. The direction flag is distinct from the
 * requested resting state. Side/turn change only at the hidden endpoint. */
static inline bool duel_hud_step(duel_hud_t *hud,unsigned side,unsigned turn,
                                bool toward_visible,bool shown,bool busy,
                                bool hand_visible,bool effect_busy) {
    assert(hud->slide<=128&&hud->side<2&&side<2);
    if(busy)return toward_visible;
    unsigned step=8;
    bool opening=toward_visible;
    if(hand_visible&&!effect_busy) {opening=true;step=16;}
    if(opening)hud->slide=hud->slide>step?hud->slide-step:0;
    else {
        hud->slide=hud->slide+step<128?hud->slide+step:128;
        if(hud->slide==128) {
            hud->side=side;hud->turn=turn;toward_visible=shown;
        }
    }
    return toward_visible;
}
#endif
