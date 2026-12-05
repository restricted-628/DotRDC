#ifndef DOTR_C500_PARTICLES_H
#define DOTR_C500_PARTICLES_H

#include "dreamcast/c500_strip.h"

enum dotr_c500_particle_kind {
    DOTR_C500_BOLT0, DOTR_C500_BOLT1, DOTR_C500_RING, DOTR_C500_SPARK,
    DOTR_C500_PARTICLE_KINDS,
};

typedef struct {
    dotr_c500_strip_corner_t corners[4];
    uint32_t order;
    uint8_t gain[4];
} dotr_c500_particle_t;

void dotr_practice_c500_particle(enum dotr_c500_particle_kind kind, const dotr_c500_particle_t *draw);

#endif
