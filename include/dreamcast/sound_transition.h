#ifndef DOTR_SOUND_TRANSITION_H
#define DOTR_SOUND_TRANSITION_H

/* Initialize the fixed stream geometry selected by the game build. */
int dotr_sound_stream_init(void);

/* Fully native game-thread audio ownership. An admitted movie is left
 * only after its player and field hook are retired. Failure leaves game
 * sound service available and can retain partially stopped voices. */
int dotr_sound_movie_enter(void);
void dotr_sound_movie_leave(void);

#endif
