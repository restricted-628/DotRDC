#ifndef DOTR_FLAME_EMITTER_H
#define DOTR_FLAME_EMITTER_H
/* Verified fixed-cell Practice emitters (TEXEFF 15 and C523 sheets 0/1).
 * The game owns the emitter; the frame copies visible quads after advancing it. */
void dotr_practice_flame_emit(void *emitter, void *view, const float velocity[3]);
#endif
