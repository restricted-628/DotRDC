#ifndef DOTR_FLAME_EMITTER_H
#define DOTR_FLAME_EMITTER_H
/* Fixed TEXEFF 15 flame cells. The game owns and advances the emitter;
 * the active ordered Practice frame takes a copy of each visible quad. */
void dotr_practice_flame_emit(void *emitter, void *view, const float velocity[3]);
#endif
