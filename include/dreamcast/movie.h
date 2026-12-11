#ifndef DOTR_DREAMCAST_MOVIE_H
#define DOTR_DREAMCAST_MOVIE_H

#include <stdbool.h>
#include <stddef.h>

enum dotr_movie_id {
    DOTR_MOVIE_OPENING,
    DOTR_MOVIE_ENDING_A,
    DOTR_MOVIE_ENDING_C
};

static inline const char *dotr_movie_path(enum dotr_movie_id id) {
    switch(id) {
    case DOTR_MOVIE_OPENING: return "/cd/MOVIE/OPMV_320.SFD";
    case DOTR_MOVIE_ENDING_A: return "/cd/MOVIE/EDMV_A5.SFD";
    case DOTR_MOVIE_ENDING_C: return "/cd/MOVIE/EDMV_C5.SFD";
    default: return NULL;
    }
}

int dotr_movie_play_id(enum dotr_movie_id id, int audio, int allow_skip,
                       bool use_indexed_decoder);

#endif
