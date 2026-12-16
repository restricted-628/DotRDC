#ifndef DOTR_EFFECT_CELL_H
#define DOTR_EFFECT_CELL_H

/* Line emitters test the remainder after incrementing a signed age.
 * With a zero period the original remainder was the age itself:
 * advance once on the transition out of the negative spawn delay.
 * Ordinary emitters instead normalize a zero period to one. */
static inline int dotr_line_cell_due(int age, unsigned char period) {
    return period ? age % period == 0 : age == 0;
}

/* Resolve the current fixed cell and advance exactly once, including on
 * clipped draws. False rejects layouts outside the selected effect set. */
int dotr_effect_step_cell(void *animation);
int dotr_effect_step_particle(void *emitter, unsigned index);
int dotr_effect_step_respawn(void *emitter, unsigned index);

#endif
