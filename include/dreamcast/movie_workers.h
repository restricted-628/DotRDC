/* Copyright (C) 2026 Joseph Black */
#ifndef DOTR_MOVIE_WORKERS_H
#define DOTR_MOVIE_WORKERS_H

#include <stdbool.h>
#include <stdint.h>

struct dotr_media_executor;
struct kosdec_sfd_player;

struct dotr_movie_worker_stats {
    uint32_t video_slices;
    uint32_t audio_slices;
};

/* Game thread. Attach the executor returned by dotr_main_media_start.
 * After checkout, each film owns its two bindings and returns them on exit.
 * Detach with NULL before the game owner joins and destroys the executor. */
int dotr_movie_set_media_executor(struct dotr_media_executor *executor);
int dotr_movie_workers_begin(bool audio);
void dotr_movie_workers_enable_video(struct kosdec_sfd_player *player);
int dotr_movie_workers_finish(void);
struct dotr_movie_worker_stats dotr_movie_worker_stats(void);

#endif
