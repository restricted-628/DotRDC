#ifndef DOTR_BATTLE_FOUNTAIN_H
#define DOTR_BATTLE_FOUNTAIN_H

/* Called synchronously by the selected controller with the current view.
 * The two populations advance their own particle clocks during capture. */
void dotr_fountain_history(void);
void dotr_fountain_flash(const void *bgra);
void dotr_fountain_band(void *animation, void *particle, const void *view);
void dotr_fountain_trail(void *trail, void *points, const void *view);
void dotr_fountain_beam(void *beam, const void *view);
void dotr_fountain_lines(void *population, const void *view);
void dotr_fountain_sparks(void *population, const void *view);
void dotr_fountain_spot(const void *disc, const void *view);
void dotr_fountain_drift(void *population, const void *view);
#endif
