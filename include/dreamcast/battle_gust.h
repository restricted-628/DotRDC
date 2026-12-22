#ifndef DOTR_BATTLE_GUST_H
#define DOTR_BATTLE_GUST_H
#include <stdint.h>

/* A B023 model-space puff, before projection. No texture address or OT. */
typedef struct {
    float position[3], width;
    int32_t frame;
    uint8_t rgba[4], model_texture, blend, orientation;
} dotr_battle_gust_t;

void dotr_battle_gust_record(const dotr_battle_gust_t *);
#endif
