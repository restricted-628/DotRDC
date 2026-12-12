#ifndef DOTR_AFTERIMAGE_DRAW_H
#define DOTR_AFTERIMAGE_DRAW_H

void dotr_duel_effect_card_session(void);
/* Snapshot the original material once before walking the projected history. */
void dotr_practice_afterimage_bind(const void *source, const void *pose);
void dotr_practice_afterimage_card(const void *pose, unsigned depth);

/* Resident bridge for members using the original four session imports.
 * The manager owns the surrounding capture and the eventual media loans. */
void dotr_overlay_card_start(void);
void dotr_overlay_card_setup(const void *source, const void *pose);
void dotr_overlay_card_draw(const void *pose, unsigned depth);
void dotr_overlay_card_finish(void);

#endif
