#ifndef DOTR_DREAMCAST_MOVIE_H
#define DOTR_DREAMCAST_MOVIE_H

#include <stdbool.h>

enum dotr_movie_id {
    DOTR_MOVIE_OPENING,
    DOTR_MOVIE_ENDING_A,
    DOTR_MOVIE_ENDING_C
};

int dotr_movie_play_id(enum dotr_movie_id id, int audio, int allow_skip,
                       bool use_indexed_decoder);

#endif
