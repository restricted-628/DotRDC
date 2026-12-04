#ifndef DOTR_C401_DRAW_H
#define DOTR_C401_DRAW_H

#include <stdint.h>

typedef struct {
    uint16_t x[4], y[4];
    float reciprocal_w[4];
    uint8_t ribbon, edge, alpha_start, alpha_end;
} dotr_c401_ribbon_quad_t;

/* Both resident calls consume the inputs before returning to the member. */
void dotr_campaign_c401_flash(unsigned gain);
void dotr_campaign_c401_ribbon(const dotr_c401_ribbon_quad_t *quad);

#endif
