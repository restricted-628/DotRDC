#ifndef DOTR_BATTLE_POOL_H
#define DOTR_BATTLE_POOL_H
#include "retained_field.h"

/* Single battle owner. Service before any authored draw; close only
 * after the arena has drained all retained frames. */
int dotr_battle_pool_service(uint32_t medium);
int dotr_battle_pool_close(void);
int dotr_battle_pool_begin(dotr_field_packet_buffer_t *out, float x, float y);
int dotr_battle_pool_finish(int invocation);
void dotr_battle_particle_record(unsigned texture, unsigned blend, unsigned mode,
    unsigned frame, unsigned rotation, unsigned rgba, unsigned xy, unsigned depth,
    unsigned order, float half);
#endif
