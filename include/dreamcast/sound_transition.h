#ifndef DOTR_SOUND_TRANSITION_H
#define DOTR_SOUND_TRANSITION_H

/* Initialize the fixed stream geometry selected by the game build. */
int dotr_sound_stream_init(void);
/* Initial game boot only, before starting any media session. */
int dotr_sound_boot_bank(void);

/* Fully native game-thread audio ownership. An admitted movie is left
 * only after its player and field hook are retired. Failure leaves game
 * sound service available and can retain partially stopped voices. */
int dotr_sound_movie_enter(void);
void dotr_sound_movie_leave(void);

enum dotr_audio_phase {
    DOTR_AUDIO_BANK_READ = 1,
    DOTR_AUDIO_BANK_DMA,
    DOTR_AUDIO_BANK_PUBLISHED,
    DOTR_AUDIO_BANK_FAILED,
    DOTR_AUDIO_MOVIE_REQUEST,
    DOTR_AUDIO_MOVIE_ADMITTED,
    DOTR_AUDIO_MOVIE_LEFT,
    DOTR_AUDIO_CLOUD_ADMITTED,
    DOTR_AUDIO_CLOUD_FAILED,
};

#ifdef DOTR_DC_AUDIO_PHASE_TRACE
/* Game thread, outside device locks. Use slot -1 for a non-bank event.
 * staging is the number of live bytes in the bank's read buffer. */
void dotr_audio_phase_sample(enum dotr_audio_phase event, int slot, unsigned staging);
#else
#define dotr_audio_phase_sample(event, slot, staging) ((void)0)
#endif

#endif
