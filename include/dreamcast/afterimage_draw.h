#ifndef DOTR_AFTERIMAGE_DRAW_H
#define DOTR_AFTERIMAGE_DRAW_H

void dotr_duel_effect_card_session(void);
/* Snapshot the original material once before walking the projected history. */
void dotr_practice_afterimage_bind(const void *source, const void *pose);
void dotr_practice_afterimage_card(const void *pose, unsigned depth);

#endif
