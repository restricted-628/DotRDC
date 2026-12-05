/* Copyright (C) 2026 Joseph Black */
#include "dreamcast/movie_workers.h"
#include "media_executor.h"

#include <kos.h>
#include <kosdec/sfd_audio.h>
#include <kosdec/sfd_mpeg.h>
#include <errno.h>

struct video_slice {
    struct kosdec_sfd_mpeg_stream *stream;
    struct kosdec_sfd_mpeg_frame *frame;
};

struct audio_slice {
    struct kosdec_sfd_audio *stream;
    int16_t *output;
    size_t frames;
    struct kosdec_adx_joint_read_result result;
};

static struct {
    struct dotr_media_executor *executor;
    uint32_t generations[DOTR_MEDIA_SERVICES];
    struct video_slice video;
    struct audio_slice audio;
    struct dotr_movie_worker_stats stats;
} movie;

enum kosdec_sfd_mpeg_stream_result __real_sfd_mpeg_pull_chunk(
    struct kosdec_sfd_mpeg_stream *, struct kosdec_sfd_mpeg_frame *);
struct kosdec_adx_joint_read_result __real_kosdec_sfd_audio_read(
    struct kosdec_sfd_audio *, int16_t *, size_t);
void sfd_player_set_cooperative_decode(struct kosdec_sfd_player *, bool);

static int decode_video(fiber_service_t *self, void *context) {
    (void)self;
    struct video_slice *job = context;
    return __real_sfd_mpeg_pull_chunk(job->stream, job->frame);
}

static int decode_audio(fiber_service_t *self, void *context) {
    (void)self;
    struct audio_slice *job = context;
    job->result = __real_kosdec_sfd_audio_read(job->stream, job->output, job->frames);
    return 0;
}

static int wait_for_receipt(enum dotr_media_service service) {
    uint32_t generation = movie.generations[service];
    if(dotr_media_request(movie.executor, service, generation) < 0)
        arch_panic("DotR: movie worker request failed");
    const uint64_t deadline = timer_ms_gettime64() + 2000;
    int result;
    while(dotr_media_take(movie.executor, service, generation, &result) < 0) {
        if(errno != EAGAIN || timer_ms_gettime64() >= deadline)
            arch_panic("DotR: movie worker did not release its decode slice");
        thd_pass();
    }
    return result;
}

enum kosdec_sfd_mpeg_stream_result __wrap_sfd_mpeg_pull_chunk(
    struct kosdec_sfd_mpeg_stream *stream, struct kosdec_sfd_mpeg_frame *frame) {
    if(!movie.generations[DOTR_MEDIA_SFD])
        return __real_sfd_mpeg_pull_chunk(stream, frame);

    movie.video = (struct video_slice){stream, frame};
    int result = wait_for_receipt(DOTR_MEDIA_SFD);
    movie.video = (struct video_slice){0};
    ++movie.stats.video_slices;
    return result;
}

struct kosdec_adx_joint_read_result __wrap_kosdec_sfd_audio_read(
    struct kosdec_sfd_audio *stream, int16_t *output, size_t frames) {
    if(!movie.generations[DOTR_MEDIA_ADX])
        return __real_kosdec_sfd_audio_read(stream, output, frames);

    movie.audio = (struct audio_slice){.stream=stream,.output=output,.frames=frames};
    (void)wait_for_receipt(DOTR_MEDIA_ADX);
    struct kosdec_adx_joint_read_result result = movie.audio.result;
    movie.audio = (struct audio_slice){0};
    ++movie.stats.audio_slices;
    return result;
}

int dotr_movie_set_media_executor(struct dotr_media_executor *executor) {
    if(movie.generations[DOTR_MEDIA_SFD] || movie.generations[DOTR_MEDIA_ADX]) {
        errno = EBUSY;
        return -1;
    }
    movie.executor = executor;
    return 0;
}

int dotr_movie_workers_begin(bool audio) {
    if(!movie.executor) {
        errno = ENXIO;
        return -1;
    }
    if(movie.generations[DOTR_MEDIA_SFD] || movie.generations[DOTR_MEDIA_ADX]) {
        errno = EBUSY;
        return -1;
    }
    if(dotr_media_bind(movie.executor, DOTR_MEDIA_SFD, decode_video, &movie.video,
                       &movie.generations[DOTR_MEDIA_SFD]) < 0)
        return -1;
    if(audio && dotr_media_bind(movie.executor, DOTR_MEDIA_ADX, decode_audio, &movie.audio,
                                &movie.generations[DOTR_MEDIA_ADX]) < 0) {
        int error = errno;
        if(dotr_movie_workers_finish() < 0)
            arch_panic("DotR: incomplete movie admission still owns a worker");
        errno = error;
        return -1;
    }
    movie.stats = (struct dotr_movie_worker_stats){0};
    return 0;
}

void dotr_movie_workers_enable_video(struct kosdec_sfd_player *player) {
    sfd_player_set_cooperative_decode(player, true);
}

int dotr_movie_workers_finish(void) {
    const uint64_t deadline = timer_ms_gettime64() + 2000;
    for(unsigned i = 0; i < DOTR_MEDIA_SERVICES; ++i) {
        uint32_t generation = movie.generations[i];
        if(generation && dotr_media_cancel(movie.executor, i, generation) < 0)
            return -1;
    }
    for(unsigned i = 0; i < DOTR_MEDIA_SERVICES; ++i) {
        uint32_t generation = movie.generations[i];
        if(!generation)
            continue;

        for(;;) {
            int idle = dotr_media_idle(movie.executor, i, generation);
            if(idle < 0)
                return -1;
            if(idle)
                break;
            if(timer_ms_gettime64() >= deadline) {
                errno = ETIMEDOUT;
                return -1;
            }
            thd_pass();
        }
        movie.generations[i] = 0;
    }
    return 0;
}

struct dotr_movie_worker_stats dotr_movie_worker_stats(void) {
    return movie.stats;
}
