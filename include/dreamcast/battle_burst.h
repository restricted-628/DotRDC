#ifndef DOTR_BATTLE_BURST_H
#define DOTR_BATTLE_BURST_H

#include <stdint.h>

/* Opposite world-space corners, subtexel source rectangle and authored
 * byte gains. The batch owns projection, ordering and TA expansion. */
typedef struct {
    struct { uint8_t r,g,b,a; } c;
    uint16_t u0,v0,u1,v1;
    uint8_t sheet,additive;
} dotr_burst_t;

void dotr_battle_burst(const dotr_burst_t *style,const void *a,const void *b,
                       const void *matrix,int front);
#endif
