/* Copyright (C) 2026 Joseph Black */
#ifndef DOTR_MOVIE_WORKERS_H
#define DOTR_MOVIE_WORKERS_H
#include <stdbool.h>

struct dotr_media_executor;
struct kosdec_sfd_system;
struct kosdec_sfd_playback;
int dotr_movie_set_media_executor(struct dotr_media_executor *);
/* begin/service return positive errno values. A pending turn still owns
 * playback; the caller may poll the display and pad, but not the player. */
int dotr_movie_workers_begin(struct kosdec_sfd_system *, struct kosdec_sfd_playback *, bool audio);
int dotr_movie_workers_service(bool *complete);
void dotr_movie_workers_finish(void);
#endif
