#ifndef DOTR_BATTLE_EMITTER_H
#define DOTR_BATTLE_EMITTER_H

/* One synchronous command per source population. The resident advances
 * ages and frame indices in place; it may not retain either pointer. */
enum {
    DOTR_EMITTER_RISE, DOTR_EMITTER_HALO, DOTR_EMITTER_SPARK, DOTR_EMITTER_RING
};
void dotr_battle_emitter(void *population, const void *view, unsigned kind);

#endif
